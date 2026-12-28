/* The adventure's gear in the inventory (ARP_Inventory.sma includes this; docs\ARP_INVENTORY.txt, "Gear").
 *
 * The weapons, armour, ammunition and drinks of the adventure mode (msscript) are items of Apollo RP like any other: they lie in the same cells, are dropped,
 * traded, searched for, left in a body and put into a hold or a home the same way, and ARP's database keeps them. There is one inventory and one wallet.
 *
 * A gear item is known by its key, "<script>#<roll in hex>" (gun_m60#8f3a21bc; #0: a plain one), and "-<state in hex>" after it for a copy that has one
 * (gun_m60#8f3a21bc-35: the high digit its wear, the low one what is mounted on a gun, silencer 1, laser sight 2, flashlight 4, scope 8: gear_attach). ARP_Core finds and saves it by that key, and asks here
 * (ARP_H9_GearMake) for one that is not in its table yet. What it is called and what it does only msscript knows: it is asked by server commands whose answer is in
 * the cvar msscript_gear_got. msscript keeps a copy of a player's gear, from which it equips him; every change of a count is told to it at once, with the count as it
 * is now. What it gives him or takes from him (loot, rounds, a drink) it asks for here, by the commands below, whose answer is in the cvar arp_h9_gear_got.
 *
 *   msscript's commands                        asked here
 *   msscript_gear_begin P, _set P "key" n, _end P   the whole list, when the two characters are joined; _set alone for each change after it
 *   msscript_gear_off P                        his character is not loaded here any more
 *   msscript_gear_info "key"                   stack|tier|name|picture|description ("": there is no such item)
 *   msscript_gear_use P "key"                  the item is used: equipped, put away, drunk. "0 text" or "1 text" (a warning), or nothing to say
 *   msscript_gear_detail P "key" item          sends him the item's grade and perks for the window, and answers the description
 *   msscript_gear_opened P                     his window was told everything anew
 *   msscript_gear_other P                      a search or an exchange of ARP's opens: one of msscript's beside it ends
 *   msscript_gear_free P 0|1                   0: he is cuffed or in jail. What he has equipped goes back into the inventory and nothing is equipped
 *   msscript_gear_hand P                       (ARP_H9Guns) puts away the gear in his hands: "1 text"; "0": it is not gear
 *   msscript_gear_guns P                       (ARP_H9Guns) the weapons in his hands and on him that are gear, " 13 32 "
 *   msscript_wallet P amount                   the wallet, when it changed
 *   msscript_gear_nades P n                    the grenades he has ("M61 Grenade"): the adventure's grenade key throws one of them, on every map
 *   msscript_gear_repair P steps               a Repair Kit is used: "0 text", or "1 text" and it is kept
 *   msscript_gear_gun P weapon attachments     (ARP_TS) Apollo RP's item of a TS weapon is used: it becomes gear and is taken out, "0 text"; "1 text": not now; "": no such gear
 *   msscript_gear_box P                        (ARP_TS) ammunition of Apollo RP's is used on an adventure map: "0 text" or "1 text"
 *   msscript_gear_throw P                      (ARP_TS) a grenade is used on an adventure map: "0" or "1 text"
 *
 *   arp_h9_gear_link P                         msscript has his character: the list is sent
 *   arp_h9_gear_give P "key" n [1]             as many as fit; 1: all of them, over the limit of cells (what a character had before there was one inventory)
 *   arp_h9_gear_take P "key" n
 *   arp_h9_gear_drop P "key"                   one of them is dropped, as the window drops it
 *   arp_h9_gear_turn P "key" "key"             one item becomes another in its cell: it is more worn, or repaired
 *   arp_h9_gear_save P                         his items are written now
 *   arp_h9_gear_kind P "key or name"           the item's number, once his window knows its name
 *   arp_h9_gear_window P [1]                   opens his window; 2: his game has been told that it is open, 1: it will be, 0: he cannot have it now
 *                                              1 at the end: his game is told again although it is open (a shop's window holds it and has just closed)
 *   arp_h9_gear_marks P "key:n key:n"          what he wields (1) and wears (2)
 *   arp_h9_wallet P delta                      changes the wallet; the answer is what it changed by
 *
 * arp_h9_gear 1 turns it on (stock 0: the adventure keeps its gear to itself). arp_h9_gear_on is 1 while it runs.
 *
 * Apollo RP's guns that their items hold in the hands (ARP_H9Guns, arp_h9_guns_held: H9Guns_HeldItems) are marked wielded the same way, with or without gear and
 * msscript: MSInv is registered here too then (plugin_precache), and the drop key drops such a gun as its item through H9Inv_DropOne. With that switch the uniform
 * worn (ARP_Uniforms) and the combat shielding switched on (ARP_H9Shielding's H9Shield_WornItem, where it has one) are marked worn without gear too, and the tile of
 * a gun's item shows what is mounted on it (ARP_H9Guns' H9Guns_Attach) as a gear gun's does.
 */

#define GEAR_MARKS       10      // what a character can have equipped at a time
#define GEAR_NADE        "M61 Grenade"
#define GEAR_REUSE_AT    256     // so many gear items in the table, and the number of one that nobody has is given to the next
#define GEAR_REUSE_AGE   10.0    // but not in the first seconds
#define GEAR_MS_KINDS    3       // the user message MSInv (msscript registers it): short item, byte tier (0: none), string picture, for each
#define GEAR_MS_MARKS    4       // short first cell, byte count, a byte for each cell
#define GEAR_MS_ATTACH   8       // byte grid (0 his cells, 1 the grid he searches), short first cell, byte count, a byte for each cell: 128 and what is mounted
#define GEAR_ATTACH_PROTO 3      // _msinv from which a game reads GEAR_MS_ATTACH

new p_Gear
new p_GearOn
new p_GearGot
new p_GearRepair
new g_GearNade                                  // the grenade's number, 0 until it was looked for, -1: there is none
new g_MsgMs
new g_Gear[INV_MAX_KINDS + 1]                   // 1: the kind is gear
new g_GearTier[INV_MAX_KINDS + 1]               // its grade, 1 and up; 0: none
new g_GearPlain[INV_MAX_KINDS + 1]              // 1: not a rolled copy: its number is never given away
new Float:g_GearAt[INV_MAX_KINDS + 1]           // when it was made
new g_GearNum
new g_GearNext
new g_GearForce                                 // 1: what arrives is kept over the limit of cells
new g_GearLink[MAX_PLAYERS + 1]                 // msscript has his list and is told of every change
new g_GearWallet[MAX_PLAYERS + 1]               // the wallet msscript was told
new g_GearMarkKind[MAX_PLAYERS + 1][GEAR_MARKS]
new g_GearMarkBits[MAX_PLAYERS + 1][GEAR_MARKS]
new g_GearMarkSend[MAX_PLAYERS + 1]             // 1: his window is to be sent the marks
new g_GearMarked[MAX_PLAYERS + 1]               // 1: it was sent some
new g_GearUniform[MAX_PLAYERS + 1]              // the item of the uniform he wears (ARP_Uniforms), which his window marks worn; 0: none
new g_GearFree[MAX_PLAYERS + 1]                 // what msscript was told: 1: free, 0: cuffed or in jail, -1: nothing yet
new g_GearGuns[MAX_PLAYERS + 1][GEAR_MARKS]     // the items that hold the guns in his hands (ARP_H9Guns), which his window marks wielded
new g_GearGunN[MAX_PLAYERS + 1]
new g_GearShield[MAX_PLAYERS + 1]               // the item of the combat shielding he has on (ARP_H9Shielding), which his window marks worn; 0: none
new g_GearAttSent[MAX_PLAYERS + 1][INV_MAX_KINDS + 1]   // what the CATALOG said is mounted on an item of Apollo RP's guns
new g_GearAttSign[MAX_PLAYERS + 1]              // ARP_H9Guns' H9Guns_AttachSign as last asked

gear_init()
{
	p_Gear = register_cvar("arp_h9_gear","0")
	p_GearOn = register_cvar("arp_h9_gear_on","0",FCVAR_SPONLY)
	p_GearGot = register_cvar("arp_h9_gear_got","0",FCVAR_SPONLY)
	set_pcvar_num(p_GearOn,0)
	p_GearRepair = register_cvar("arp_h9_gear_repair","5")

	register_srvcmd("arp_h9_gear_link","CmdGearLink")
	register_srvcmd("arp_h9_gear_give","CmdGearGive")
	register_srvcmd("arp_h9_gear_take","CmdGearTake")
	register_srvcmd("arp_h9_gear_drop","CmdGearDrop")
	register_srvcmd("arp_h9_gear_turn","CmdGearTurn")
	register_srvcmd("arp_h9_gear_save","CmdGearSave")
	register_srvcmd("arp_h9_gear_kind","CmdGearKind")
	register_srvcmd("arp_h9_gear_window","CmdGearWindow")
	register_srvcmd("arp_h9_gear_marks","CmdGearMarks")
	register_srvcmd("arp_h9_wallet","CmdWallet")
}

// What is worn (docs\ARP_INVENTORY.txt, "Condition") is mended with this
public ARP_RegisterItems()
	if(h9_cfg_num("arp_h9_gear",0))
		ARP_RegisterItem("Repair Kit","GearRepair","Mends the weapon in your hands, or what you wear.",1)

// the core takes the kit as this returns: one that mended nothing is put back
public GearRepair(id,item)
{
	new cmd[64],text[160]
	if(g_GearLink[id])
	{
		formatex(cmd,63,"msscript_gear_repair %d %d",id,clamp(get_pcvar_num(p_GearRepair),1,15))
		gear_ask(text,159,cmd)
	}

	if(!text[0] || !text[1])
		copy(text,159,"1 You cannot use that now.")

	if(text[0] != '0')
		ARP_SetUserItemNum(id,item,ARP_GetUserItemNum(id,item) + 1)

	inv_note(id,text[0] != '0',text[2])
}

stock gear_nade()
{
	if(!g_GearNade)
	{
		new name[33]
		g_GearNade = ARP_ItemByKey(GEAR_NADE)
		if(g_GearNade > 0)
			ARP_GetItemName(g_GearNade,name,32)
		if(!equali(name,GEAR_NADE))
			g_GearNade = -1
	}

	return g_GearNade
}

stock gear_nades(id,num)
{
	server_cmd("msscript_gear_nades %d %d",id,num)
	server_exec()
}

// msscript is on this server, and knows gear
stock bool:gear_there()
{
	static there
	if(!there)
		there = get_cvar_pointer("msscript_gear")

	return there != 0
}

stock bool:gear_server()
	return gear_there() && get_pcvar_num(p_Gear)

// Apollo RP's own items are marked in the window as gear is: arp_h9_guns_held (with arp_h9_guns), on a server with or without gear
stock bool:gear_arp_marks()
{
	static held,guns
	if(!held)
	{
		held = get_cvar_pointer("arp_h9_guns_held")
		guns = get_cvar_pointer("arp_h9_guns")
	}

	return held && guns && get_pcvar_num(held) && get_pcvar_num(guns)
}

// twice a second: the switch is told to msscript, each wallet that changed, who was cuffed or let go, and the uniform and the shielding each wears
stock gear_tick(const players[],num)
{
	new on = gear_server() ? 1 : 0
	if(get_pcvar_num(p_GearOn) != on)
	{
		set_pcvar_num(p_GearOn,on)

		for(new i;i < num && !on;i++)
			gear_unlink(players[i])
	}

	new bool:arp = gear_arp_marks()
	for(new i;i < num && (on || arp);i++)
	{
		new id = players[i],uni = gear_uniform(id),shield = arp ? gear_shield(id) : 0
		if(uni != g_GearUniform[id] || shield != g_GearShield[id])
		{
			g_GearUniform[id] = uni
			g_GearShield[id] = shield
			g_GearMarkSend[id] = 1
			inv_kick(id)
		}
	}

	// the guns that items hold, and what is mounted on them, for an open window
	for(new i;i < num;i++)
	{
		new id = players[i]
		if(!g_Open[id])
			continue

		if(gear_guns_changed(id))
		{
			g_GearMarkSend[id] = 1
			inv_kick(id)
		}

		new sign = gear_gun_ask("H9Guns_AttachSign",id,0)
		if(sign != g_GearAttSign[id])
		{
			g_GearAttSign[id] = sign
			g_GearMarkSend[id] = 1
			inv_kick(id)
			for(new kind = 1;kind <= INV_MAX_KINDS;kind++)
				if(g_CatSent[id][kind])
					gear_att_check(id,kind)
		}
	}

	for(new i;i < num;i++)
	{
		new id = players[i]
		if(!g_GearLink[id])
			continue

		if(ARP_GetUserWallet(id) != g_GearWallet[id])
			gear_wallet(id)

		new free = tr_restrained(id) ? 0 : 1
		if(free != g_GearFree[id])
		{
			g_GearFree[id] = free
			server_cmd("msscript_gear_free %d %d",id,free)
			server_exec()
		}
	}
}

stock gear_wallet(id)
{
	g_GearWallet[id] = ARP_GetUserWallet(id)
	server_cmd("msscript_wallet %d %d",id,g_GearWallet[id])
	server_exec()
}

stock gear_unlink(id)
{
	if(!g_GearLink[id])
		return

	g_GearLink[id] = 0
	for(new i;i < GEAR_MARKS;i++)
		g_GearMarkKind[id][i] = 0

	server_cmd("msscript_gear_off %d",id)
	server_exec()
}

// a key may go into a command line: the letters of a script's name and a roll
stock bool:gear_key_ok(const key[])
{
	new i,hash
	for(;key[i];i++)
	{
		if(key[i] == '#')
			hash++
		else if(!isalnum(key[i]) && key[i] != '_' && key[i] != '/' && key[i] != '-' && key[i] != '.')
			return false
	}

	return i > 2 && hash == 1
}

// a command of msscript's and its answer
stock gear_ask(out[],len,const cmd[])
{
	set_cvar_string("msscript_gear_got","")
	server_cmd("%s",cmd)
	server_exec()

	return get_cvar_string("msscript_gear_got",out,len)
}

// the next part of a line split by |, from at on; returns where the one after it begins
stock gear_part(const text[],at,out[],len)
{
	new n
	for(;text[at] && text[at] != '|';at++)
		if(n < len)
			out[n++] = text[at]

	out[n] = 0

	return text[at] ? at + 1 : at
}

// the number of a gear item that nobody has and no container holds, to be made another one; 0: none
stock gear_unused()
{
	if(g_GearNum < GEAR_REUSE_AT)
		return 0

	static held[INV_MAX_KINDS + 1]
	for(new k;k <= INV_MAX_KINDS;k++)
		held[k] = 0

	for(new h = 1;h <= INV_HOLDERS;h++)
		for(new c;c < INV_MAX_CELLS;c++)
			if(g_CK[h][c] > 0 && g_CK[h][c] <= INV_MAX_KINDS)
				held[g_CK[h][c]] = 1

	new Float:now = get_gametime(),players[MAX_PLAYERS],num
	get_players(players,num)

	for(new n;n < INV_MAX_KINDS;n++)
	{
		if(++g_GearNext > INV_MAX_KINDS)
			g_GearNext = 1

		new k = g_GearNext
		if(!g_Gear[k] || g_GearPlain[k] || held[k] || now - g_GearAt[k] < GEAR_REUSE_AGE)
			continue

		new has
		for(new i;i < num && !has;i++)
			has = ARP_GetUserItemNum(players[i],k)

		if(!has)
			return k
	}

	return 0
}

// An implant that is installed (msscript's implants: the script is implant_<name>, and bit 0 of the state after the "-" is "installed", inventory.h
// MSSTATE_INSTALLED) is bound to its owner like Cloning Insurance: the window and the drop key cannot drop it, and it cannot be given, exchanged, sold, stored or
// taken out of a container, until a doctor removes it. Removing it makes it another key, which is not bound.
stock bool:gear_installed(const key[])
{
	if(strncmp(key,"implant_",8))
		return false

	new at = contain(key,"-"),last
	if(at < 0)
		return false

	for(;key[at + 1];at++)
		last = key[at + 1]

	// the state's last hex digit: bit 0 is set for 1 3 5 7 9 b d f
	return (last >= '0' && last <= '9' ? (last - '0') : ((last | 32) - 'a' + 10)) & 1 ? true : false
}

// ARP_Core: an item of this key is wanted, and is not in its table
public ARP_H9_GearMake(const key[])
{
	if(!p_Gear || !get_pcvar_num(p_Gear) || !gear_key_ok(key))
		return 0

	new text[256],cmd[80],name[33],picture[33],desc[64],part[12],stack = 1,tier,roll = contain(key,"#")

	if(gear_server())
	{
		formatex(cmd,79,"msscript_gear_info ^"%s^"",key)
		gear_ask(text,255,cmd)
	}

	if(text[0])
	{
		new at = gear_part(text,0,part,11)
		stack = clamp(str_to_num(part),1,INV_MAX_STACK)
		at = gear_part(text,at,part,11)
		tier = clamp(str_to_num(part),0,255)
		at = gear_part(text,at,name,32)
		at = gear_part(text,at,picture,32)
		gear_part(text,at,desc,63)
	}

	// msscript is not here, or does not know it any more: it is kept under its script's name
	if(!name[0])
	{
		copy(name,min(roll,32),key)
		replace_all(name,32,"_"," ")
		ucfirst(name)
		copy(picture,32,name)
	}

	new old = gear_unused(),kind = ARP_RegisterGear(key,name,picture,"GearUse",desc,old)
	if(kind < 1)
		return 0

	if(kind > INV_MAX_KINDS)
	{
		log_amx("[ARP] inventory: there are more than %d kinds of item: %s has no place in the cells",INV_MAX_KINDS,key)

		return kind
	}

	if(!g_Gear[kind])
		g_GearNum++

	g_Gear[kind] = 1
	g_GearTier[kind] = tier
	g_GearPlain[kind] = equal(key[roll + 1],"0")
	g_GearAt[kind] = get_gametime()
	g_StackOf[kind] = stack
	g_Quest[kind] = gear_installed(key) ? 2 : 0

	for(new id = 1;id <= MAX_PLAYERS;id++)
		g_CatSent[id][kind] = 0

	return kind
}

stock bool:gear_kind(kind)
	return kind > 0 && kind <= INV_MAX_KINDS && g_Gear[kind]

// what is mounted on a gun of the gear: silencer 1, laser sight 2, flashlight 4, scope 8 (the CATALOG byte, docs\ARP_INVENTORY.txt section 5). It is the low hex
// digit of the state after the key's "-" (msscript's inventory.h MSSTATE_ATTACH); 0 for a key without a state and for any item that is not gear
stock gear_attach(kind)
{
	if(!gear_kind(kind))
		return 0

	new key[33]
	ARP_GetItemKey(kind,key,32)

	new hash = contain(key,"#")
	if(hash < 0)
		return 0

	new dash = contain(key[hash],"-")
	if(dash < 0)
		return 0

	new len = strlen(key),c = len > hash + dash + 1 ? key[len - 1] : 0
	if(c >= '0' && c <= '9')
		return c - '0'
	if(c >= 'a' && c <= 'f')
		return c - 'a' + 10
	if(c >= 'A' && c <= 'F')
		return c - 'A' + 10

	return 0
}

stock gear_tell(id,kind,num)
{
	new key[33]
	ARP_GetItemKey(kind,key,32)
	server_cmd("msscript_gear_set %d ^"%s^" %d",id,key,num)
	server_exec()
}

// ARP_Core: the player's count of an item changed
public ARP_H9_ItemCount(id,item,old,num)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_Open[id] && item > 0 && item <= INV_MAX_KINDS && g_CatSent[id][item])
		gear_att_check(id,item)

	if(id < 1 || id > MAX_PLAYERS || !g_GearLink[id])
		return

	if(gear_kind(item))
		gear_tell(id,item,num)
	else if(item == gear_nade())
		gear_nades(id,num)
}

// the item's handler: ARP_Core calls it when the player uses one
public GearUse(id,item)
{
	if(!gear_kind(item))
		return

	if(!g_GearLink[id])
	{
		inv_note(id,1,"You cannot use that now.")

		return
	}

	new key[33],cmd[80],text[160]
	ARP_GetItemKey(item,key,32)
	formatex(cmd,79,"msscript_gear_use %d ^"%s^"",id,key)
	gear_ask(text,159,cmd)

	if(text[0] && text[1])
		inv_note(id,text[0] == '1',text[2])
}

// INFO on gear: the window is sent the grade and the perks, then the description
stock gear_info(id,kind)
{
	new key[33],cmd[80],text[160]
	ARP_GetItemKey(kind,key,32)

	if(gear_server() && gear_key_ok(key))
	{
		formatex(cmd,79,"msscript_gear_detail %d ^"%s^" %d",id,key,kind)
		gear_ask(text,159,cmd)
	}

	inv_send_desc(id,kind,text[0] ? text : "No description.")
}

// ---- what the window is told of gear (MSInv), in a game that reads it

stock bool:gear_window(id)
{
	if(!gear_server() || is_user_bot(id))
		return false

	// msscript registers MSInv at map start: get_user_msgid knows only the game DLL's messages under Metamod-R and answered 0, so the
	// engine is asked for the number the name has (docs\PITFALLS.txt, 2)
	if(g_MsgMs <= 0)
		g_MsgMs = engfunc(EngFunc_RegUserMsg,"MSInv",-1)

	new says[8]
	get_user_info(id,"_msinv",says,7)

	return g_MsgMs > 0 && str_to_num(says) > 0
}

// after a CATALOG: the grade and the picture of each gear kind in it
// a kind made while msscript did not answer has no grade (0); msscript gives every item one (1 and up), so it is asked again as the kind is sent,
// else the tile shows no grade colour until the item is clicked and its detail brings it
stock gear_tier_ask(kind)
{
	if(g_GearTier[kind] || !gear_server())
		return

	new key[33],cmd[80],text[256],part[12]
	ARP_GetItemKey(kind,key,32)
	if(!gear_key_ok(key))
		return
	formatex(cmd,79,"msscript_gear_info ^"%s^"",key)
	gear_ask(text,255,cmd)
	if(!text[0])
		return

	new at = gear_part(text,0,part,11)
	gear_part(text,at,part,11)
	g_GearTier[kind] = clamp(str_to_num(part),0,255)
}

stock gear_send_kinds(id,const kinds[],first,count)
{
	new n
	for(new k = first;k < first + count;k++)
		n += gear_kind(kinds[k]) ? 1 : 0
	for(new k = first;k < first + count;k++)
		if(gear_kind(kinds[k]))
			gear_tier_ask(kinds[k])

	if(!n || !gear_window(id))
		return

	new key[33],at = first,left = n
	while(left > 0)
	{
		// an entry is at most 36 bytes
		new some = min(left,5)
		engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgMs,Float:{0.0,0.0,0.0},id)
		write_byte(GEAR_MS_KINDS)
		write_byte(some)
		for(new done;done < some;at++)
		{
			if(!gear_kind(kinds[at]))
				continue

			ARP_GetItemPicture(kinds[at],key,32)
			write_short(kinds[at])
			write_byte(g_GearTier[kinds[at]])
			write_string(key)
			done++
		}
		message_end()
		left -= some
	}
}

// The item of the uniform he wears (ARP_Uniforms' H9_UniformWornItem), 0 for none or without that plugin. The plugin and its function are looked up once a
// map; callfunc_begin_i answers 1 only for a plugin that runs
stock gear_uniform(id)
{
	static pid = -2,fid = -1
	if(pid == -2)
	{
		pid = find_plugin_byfile("ARP_Uniforms.amxx")
		fid = pid >= 0 ? get_func_id("H9_UniformWornItem",pid) : -1
	}

	if(pid < 0 || fid < 0 || callfunc_begin_i(fid,pid) != 1)
		return 0

	callfunc_push_int(id)
	new kind = callfunc_end()

	return kind > 0 && kind <= INV_MAX_KINDS ? kind : 0
}

// A question to ARP_H9Guns about a player and an item (H9Guns_Attach, H9Guns_AttachSign); 0 when it does not run. Looked up once a map
stock gear_gun_ask(const func[],id,item)
{
	static pid = -2,fatt = -1,fsign = -1
	if(pid == -2)
	{
		pid = find_plugin_byfile("ARP_H9Guns.amxx")
		fatt = pid >= 0 ? get_func_id("H9Guns_Attach",pid) : -1
		fsign = pid >= 0 ? get_func_id("H9Guns_AttachSign",pid) : -1
	}

	new fid = equal(func,"H9Guns_Attach") ? fatt : fsign
	if(pid < 0 || fid < 0 || callfunc_begin_i(fid,pid) != 1)
		return 0

	callfunc_push_int(id)
	if(fid == fatt)
		callfunc_push_int(item)

	return callfunc_end()
}

// what the tile of an item shows mounted on it (the CATALOG flags): a gear gun's from its key, a gun of Apollo RP's from ARP_H9Guns (arp_h9_guns_held)
stock gear_tile_attach(id,kind)
{
	if(gear_kind(kind))
		return gear_attach(kind)

	return id >= 1 && id <= MAX_PLAYERS ? clamp(gear_gun_ask("H9Guns_Attach",id,kind),0,15) : 0
}

// what is mounted, in words ("silencer, scope"); false for nothing
stock bool:gear_attach_words(flags,out[],len)
{
	new const words[4][] = {"silencer","laser sight","flashlight","scope"}
	out[0] = 0
	for(new b;b < 4;b++)
		if(flags & (1 << b))
		{
			if(out[0])
				add(out,len,", ")
			add(out,len,words[b])
		}

	return out[0] != 0
}

// the CATALOG entry of an item of Apollo RP's guns is sent again when what is mounted on it changed
stock gear_att_check(id,kind)
{
	if(gear_kind(kind))
		return

	new flags = gear_tile_attach(id,kind)
	if(flags == g_GearAttSent[id][kind])
		return

	new one[1]
	one[0] = kind
	inv_send_catalog(id,one,1)
}

// The item of the combat shielding he has on (ARP_H9Shielding's H9Shield_WornItem), 0 for none or without that plugin or function. Looked up once a map
stock gear_shield(id)
{
	static pid = -2,fid = -1
	if(pid == -2)
	{
		pid = find_plugin_byfile("ARP_H9Shielding.amxx")
		fid = pid >= 0 ? get_func_id("H9Shield_WornItem",pid) : -1
	}

	if(pid < 0 || fid < 0 || callfunc_begin_i(fid,pid) != 1)
		return 0

	callfunc_push_int(id)
	new kind = callfunc_end()

	return kind > 0 && kind <= INV_MAX_KINDS ? kind : 0
}

// The items that hold the guns in his hands (ARP_H9Guns' H9Guns_HeldItems, arp_h9_guns_held), into g_GearGuns; true when they changed. The plugin and its
// function are looked up once a map
stock bool:gear_guns_changed(id)
{
	static pid = -2,fid = -1
	if(pid == -2)
	{
		pid = find_plugin_byfile("ARP_H9Guns.amxx")
		fid = pid >= 0 ? get_func_id("H9Guns_HeldItems",pid) : -1
	}

	new list[GEAR_MARKS],n
	if(pid >= 0 && fid >= 0 && callfunc_begin_i(fid,pid) == 1)
	{
		callfunc_push_int(id)
		callfunc_push_array(list,GEAR_MARKS,true)
		callfunc_push_int(GEAR_MARKS)
		n = clamp(callfunc_end(),0,GEAR_MARKS)
	}

	new bool:changed = n != g_GearGunN[id]
	for(new i;i < n;i++)
	{
		if(list[i] != g_GearGuns[id][i])
			changed = true
		g_GearGuns[id][i] = list[i]
	}
	g_GearGunN[id] = n

	return changed
}

// what is mounted on each one of an item of Apollo RP's guns a player has (ARP_H9Guns' H9Guns_UnitAttach), in the order of his cells; how many
stock gear_gun_units(id,kind,units[],max)
{
	static pid = -2,fid = -1
	if(pid == -2)
	{
		pid = find_plugin_byfile("ARP_H9Guns.amxx")
		fid = pid >= 0 ? get_func_id("H9Guns_UnitAttach",pid) : -1
	}

	if(pid < 0 || fid < 0 || callfunc_begin_i(fid,pid) != 1)
		return 0

	callfunc_push_int(id)
	callfunc_push_int(kind)
	callfunc_push_array(units,max,true)
	callfunc_push_int(max)

	return clamp(callfunc_end(),0,max)
}

// MS_ATTACH to a game that reads it: what is mounted on the own of each cell of a grid (a player's, or a container's), so that two of one gun that
// differ show apart. A cell of several says what all of them agree on. Grid 0: the player's own cells; 1: the grid he searches (holder)
stock gear_send_cell_attach(to,holder,grid,cells)
{
	if(!gear_marks_window(to) || cells < 1)
		return

	new says[8]
	get_user_info(to,"_msinv",says,7)
	if(str_to_num(says) < GEAR_ATTACH_PROTO)
		return

	static flags[INV_MAX_CELLS],units[64]
	new set[INV_MAX_CELLS]
	cells = min(cells,INV_MAX_CELLS)
	for(new c;c < cells;c++)
	{
		new kind = g_CK[holder][c]
		if(set[c])
			continue
		if(kind < 1)
		{
			flags[c] = 128
			set[c] = 1
			continue
		}

		new n = !gear_kind(kind) && holder <= MAX_PLAYERS ? gear_gun_units(holder,kind,units,64) : 0,at
		for(new d = c;d < cells;d++)
		{
			if(g_CK[holder][d] != kind)
				continue

			new value = gear_kind(kind) ? gear_attach(kind) : 0
			if(!gear_kind(kind) && n)
			{
				value = -1
				for(new u;u < g_CN[holder][d];u++)
				{
					new one = at < n ? units[at] : 0
					at++
					value = value < 0 || value == one ? one : 0
				}
				value = max(value,0)
			}

			flags[d] = 128 | (value & 15)
			set[d] = 1
		}
	}

	for(new first;first < cells;first += 180)
	{
		new count = min(180,cells - first)
		engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgMs,Float:{0.0,0.0,0.0},to)
		write_byte(GEAR_MS_ATTACH)
		write_byte(grid)
		write_short(first)
		write_byte(count)
		for(new c = first;c < first + count;c++)
			write_byte(flags[c])
		message_end()
	}
}

// a window that is sent MARKS: one with gear, or one of a server that marks the guns items hold (MSInv registered by msscript or by plugin_precache)
stock bool:gear_marks_window(id)
{
	if(gear_window(id))
		return true

	if(is_user_bot(id))
		return false

	// the name is registered by then only with gear (msscript) or the guns held (ARP_Inventory's plugin_precache): never made here
	if(g_MsgMs <= 0 && (gear_server() || gear_arp_marks()))
		g_MsgMs = engfunc(EngFunc_RegUserMsg,"MSInv",-1)

	new says[8]
	get_user_info(id,"_msinv",says,7)

	return g_MsgMs > 0 && str_to_num(says) > 0
}

// the marks of the cells: what is wielded and worn, the first cell of its kind; the uniform he wears is worn too, and a gun its item holds is wielded
stock gear_send_marks(id)
{
	g_GearMarkSend[id] = 0

	new any,marks[INV_MAX_CELLS]
	for(new i;i < GEAR_MARKS;i++)
	{
		new kind = g_GearMarkKind[id][i]
		for(new c;kind && c < INV_MAX_CELLS;c++)
			if(g_CK[id][c] == kind && !marks[c])
			{
				marks[c] = g_GearMarkBits[id][i]
				any = 1
				break
			}
	}

	new uni = g_GearUniform[id]
	for(new c;uni && c < INV_MAX_CELLS;c++)
		if(g_CK[id][c] == uni)
		{
			marks[c] |= 2
			any = 1
			break
		}

	new shield = g_GearShield[id]
	for(new c;shield && c < INV_MAX_CELLS;c++)
		if(g_CK[id][c] == shield)
		{
			marks[c] |= 2
			any = 1
			break
		}

	gear_send_cell_attach(id,id,0,min(inv_shown(id),INV_MAX_CELLS))

	gear_guns_changed(id)
	for(new i;i < g_GearGunN[id];i++)
	{
		new kind = g_GearGuns[id][i]
		for(new c;kind && c < INV_MAX_CELLS;c++)
			if(g_CK[id][c] == kind && !(marks[c] & 1))
			{
				marks[c] |= 1
				any = 1
				break
			}
	}

	if((!any && !g_GearMarked[id]) || !gear_marks_window(id))
		return

	g_GearMarked[id] = any

	new cells = min(inv_shown(id),180)
	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgMs,Float:{0.0,0.0,0.0},id)
	write_byte(GEAR_MS_MARKS)
	write_short(0)
	write_byte(cells)
	for(new c;c < cells;c++)
		write_byte(marks[c])
	message_end()
}

// his window was sent an OPEN, which empties it: msscript adds its part
stock gear_opened(id)
{
	g_GearMarkSend[id] = 1
	g_GearMarked[id] = 1

	if(g_GearLink[id])
	{
		server_cmd("msscript_gear_opened %d",id)
		server_exec()
	}
}

// a search, a container or an exchange of ARP's opens beside his cells
stock gear_other(id)
{
	if(gear_there())
	{
		server_cmd("msscript_gear_other %d",id)
		server_exec()
	}
}

// ---- msscript's commands

// the player a command names; 0 when his character is not loaded
stock gear_player()
{
	new text[8]
	read_argv(1,text,7)
	new id = str_to_num(text)

	return id > 0 && id <= MAX_PLAYERS && is_user_connected(id) && g_On[id] ? id : 0
}

stock gear_answer(n)
{
	set_pcvar_num(p_GearGot,n)

	return PLUGIN_HANDLED
}

public CmdGearLink()
{
	new id = gear_player()

	// the saved places of his items come first: what is added before them would count as rearranged by him
	if(!id || !gear_server() || g_DbPending[id])
		return gear_answer(0)

	server_cmd("msscript_gear_begin %d",id)
	server_exec()

	for(new kind = 1;kind <= INV_MAX_KINDS;kind++)
	{
		if(!g_Gear[kind])
			continue

		new num = ARP_GetUserItemNum(id,kind)
		if(num > 0)
			gear_tell(id,kind,num)
	}

	g_GearLink[id] = 1
	g_GearFree[id] = -1
	gear_wallet(id)
	gear_nades(id,gear_nade() > 0 ? ARP_GetUserItemNum(id,gear_nade()) : 0)
	server_cmd("msscript_gear_end %d",id)
	server_exec()

	return gear_answer(1)
}

public CmdGearGive()
{
	new id = gear_player(),key[33],text[12],got
	read_argv(2,key,32)
	read_argv(3,text,11)
	new count = str_to_num(text)
	read_argv(4,text,11)
	new force = str_to_num(text)

	if(id && count > 0)
	{
		new kind = ARP_ItemByKey(key)
		if(kind > 0)
		{
			new had = ARP_GetUserItemNum(id,kind)
			got = force ? count : min(count,ARP_InvRoom(id,kind,count))

			g_GearForce = force
			if(got > 0)
				ARP_SetUserItemNum(id,kind,had + got)
			g_GearForce = 0

			got = ARP_GetUserItemNum(id,kind) - had
		}
	}

	return gear_answer(max(0,got))
}

public CmdGearTake()
{
	new id = gear_player(),key[33],text[12],got
	read_argv(2,key,32)
	read_argv(3,text,11)

	if(id)
	{
		new kind = ARP_ItemByKey(key),had = kind > 0 ? ARP_GetUserItemNum(id,kind) : 0
		got = clamp(str_to_num(text),0,had)
		if(got > 0)
			ARP_SetUserItemNum(id,kind,had - got)
	}

	return gear_answer(got)
}

// the one that is equipped: the cell with its mark. The player is told why when it stays
public CmdGearDrop()
{
	new id = gear_player(),key[33]
	read_argv(2,key,32)

	new kind = id && is_user_alive(id) ? ARP_ItemByKey(key) : 0
	for(new c;kind > 0 && c < INV_MAX_CELLS;c++)
		if(g_CK[id][c] == kind)
		{
			new rc = inv_op_drop(id,c,1)
			inv_flush(id)

			return gear_answer(rc ? 0 : 1)
		}

	return gear_answer(0)
}

// ARP_H9Guns (callfunc): the drop key on a gun its item holds drops one of the item from its cell, as the window does; 1 when it went, 0 when not (the player is told
// why), -1 when his items are not in cells here (ARP's own drop is his)
public H9Inv_DropOne(id,kind)
{
	if(id < 1 || id > MAX_PLAYERS || !g_On[id] || kind < 1 || kind > INV_MAX_KINDS)
		return -1

	if(!is_user_alive(id))
		return 0

	for(new c;c < INV_MAX_CELLS;c++)
		if(g_CK[id][c] == kind && !g_Res[id][c])
		{
			new rc = inv_op_drop(id,c,1)
			inv_flush(id)

			return rc ? 0 : 1
		}

	inv_note(id,1,"That is held in your exchange or on the bench.")

	return 0
}

// the cell is changed here, so the counts that follow arrange nothing. An item in an exchange stays as it is
public CmdGearTurn()
{
	new id = gear_player(),from[33],to[33]
	read_argv(2,from,32)
	read_argv(3,to,32)

	if(!id || !gear_key_ok(from) || !gear_key_ok(to) || equal(from,to))
		return gear_answer(0)

	new was = ARP_ItemByKey(from)

	return gear_answer(H9Inv_Turn(id,was,was > 0 ? ARP_ItemByKey(to) : 0))
}

// ARP_H9Shielding (callfunc) too: one of an item, alone in its cell, becomes one of another in the same cell; 1 when it did
public H9Inv_Turn(id,was,now)
{
	new cell = -1
	if(id < 1 || id > MAX_PLAYERS || !g_On[id] || was == now || was < 1 || now < 1 || now > INV_MAX_KINDS || was > INV_MAX_KINDS)
		return 0

	for(new c;c < INV_MAX_CELLS && cell < 0;c++)
		if(g_CK[id][c] == was && g_CN[id][c] == 1 && !g_Res[id][c])
			cell = c

	if(cell < 0)
		return 0

	g_CK[id][cell] = now
	for(new i;i < GEAR_MARKS;i++)
		if(g_GearMarkKind[id][i] == was)
		{
			g_GearMarkKind[id][i] = now
			break
		}

	g_Self[id]++
	ARP_SetUserItemNum(id,now,ARP_GetUserItemNum(id,now) + 1)
	ARP_SetUserItemNum(id,was,ARP_GetUserItemNum(id,was) - 1)
	g_Self[id]--

	g_GearMarkSend[id] = 1
	inv_set_over(id)
	inv_kick(id)

	return 1
}

public CmdGearSave()
{
	new id = gear_player()
	if(id)
		ARP_SaveUser(id)

	return gear_answer(id ? 1 : 0)
}

public CmdGearKind()
{
	new id = gear_player(),key[33],kind
	read_argv(2,key,32)

	if(id && g_Open[id] && !g_PendOpen[id])
	{
		kind = ARP_ItemByKey(key)
		if(kind < 1 || kind > INV_MAX_KINDS)
			kind = 0
		else if(!g_CatSent[id][kind])
		{
			new one[1]
			one[0] = kind
			if(!inv_send_catalog(id,one,1))
				kind = 0
		}
	}

	return gear_answer(kind)
}

public CmdGearWindow()
{
	new id = gear_player()
	if(!id || !inv_window(id) || !is_user_alive(id) || g_TrState[id] == TR_TRADING)
		return gear_answer(0)

	if(g_SrTarget[id])
		sr_end(id,-1)

	new again[4]
	read_argv(2,again,3)
	if(!g_Open[id] || str_to_num(again))
		inv_open(id)

	return gear_answer(g_Open[id] ? (g_PendOpen[id] ? 1 : 2) : 0)
}

// ARP_H9Mech (callfunc): the gear he wields and wears now, as msscript marks it. How many went into items
public H9Inv_GearOn(id,items[],max)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	new n
	for(new i;i < GEAR_MARKS && n < max;i++)
		if(g_GearMarkKind[id][i] > 0)
			items[n++] = g_GearMarkKind[id][i]

	return n
}

// ARP_H9Carry (callfunc): the gear he wears now (the armour msscript marks worn, 2), one unit of each, which weighs nothing on his back. How many went into items
public H9Inv_GearWorn(id,items[],max)
{
	if(id < 1 || id > MAX_PLAYERS || !g_GearLink[id])
		return 0

	new n
	for(new i;i < GEAR_MARKS && n < max;i++)
		if(g_GearMarkKind[id][i] > 0 && (g_GearMarkBits[id][i] & 2))
			items[n++] = g_GearMarkKind[id][i]

	return n
}

public CmdGearMarks()
{
	new id = gear_player()
	if(!id)
		return gear_answer(0)

	new text[420],one[40],n
	read_argv(2,text,419)

	for(new i;i < GEAR_MARKS;i++)
		g_GearMarkKind[id][i] = 0

	for(new at;text[at] && n < GEAR_MARKS;)
	{
		new len
		for(;text[at] && text[at] != ' ';at++)
			if(len < 39)
				one[len++] = text[at]

		one[len] = 0
		while(text[at] == ' ')
			at++

		new colon = contain(one,":")
		if(colon < 1)
			continue

		g_GearMarkBits[id][n] = str_to_num(one[colon + 1])
		one[colon] = 0

		new kind = ARP_ItemByKey(one)
		if(kind > 0 && kind <= INV_MAX_KINDS)
			g_GearMarkKind[id][n++] = kind
	}

	g_GearMarkSend[id] = 1
	inv_kick(id)

	return gear_answer(n)
}

public CmdWallet()
{
	new id = gear_player(),text[16]
	if(!id)
		return gear_answer(0)

	read_argv(2,text,15)
	new had = ARP_GetUserWallet(id),now = max(min(had,0),had + str_to_num(text))
	if(now != had)
		ARP_SetUserWallet(id,now)

	gear_wallet(id)

	return gear_answer(g_GearWallet[id] - had)
}
