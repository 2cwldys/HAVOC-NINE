#include <amxmodx>
#include <amxmisc>
#include <engine>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <tsx>
#include <tsfun>
#include <ApolloRP_Chat>
#include <ApolloRP_Items>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Carry>

// H9: ARP_H9Carry -- carry weight (arp_h9_carry 1; docs\ARP_CARRY.txt is the guide).
//
// THE LOAD: what a player's items weigh (configs\arp\weights.ini: an item's own line, else the longest of the word rules its name holds, else
// arp_h9_carry_default kg) and the guns in his hands that no item of his stands for (a gun TS gave him, one off the ground): by their class, the "@" lines of
// weights.ini. A gun's item weighs as its class too, so a gun weighs the same in the hands and in a cell. The money weighs nothing. Nothing is saved: the
// load is worked out from what he carries, kept up to date with every change of a count (ARP_H9_ItemCount) and counted again from the start when his
// character is ready, when he spawns and every half minute.
//
// THE CAPACITY: arp_h9_carry_base kg, and the best backpack he carries (the items Small Backpack and Large Backpack, registered here: arp_h9_carry_backpack_small
// and _large), the faction uniform he wears (arp_h9_carry_uniform; ARP_Uniforms) or the space suit (arp_h9_carry_suit), and the Strength of his msscript
// character (arp_h9_carry_strength kg a point, at most arp_h9_carry_strength_max). All of it arp_h9_carry_spice percent more while he is on Spice
// (ARP_H9_SpiceOn and ARP_H9_SpiceOff of ARP_H9Mining).
//
// THE STRENGTH KEPT (below, at "the Strength kept"): on an adventure map the server command msscript_stat says it; on a roleplay map no msscript character is
// in play, and the Strength his character last had on an adventure map counts. It is kept with the character, as ARP_H9PiecePay keeps the cap: the table
// arp_h9_strength (authid, strength) under the key ARP keeps his rows under (Player_Ready reads it, Player_Save writes it), and a central character's data,
// the key "strength" (the points), which ARP_H9Central reads and writes with H9Central_StrengthLoad/Get/Drop. Only a value msscript said twice in a row for
// the same character is kept, so that a character never takes another's. A character that was never on an adventure map has none: 0.
//
// WHAT THE LOAD DOES (the load is the weight in hundredths of the capacity; every step is a cvar):
//   speed    full up to arp_h9_carry_slow percent, then down evenly to arp_h9_carry_slow_min percent of it at a full load (ARP_SetUserSpeed, Speed_Mul: it is
//            multiplied with what hunger, cuffs and the others set)
//   jumps    from arp_h9_carry_jump percent the upward speed of a jump from the ground is cut, to arp_h9_carry_jump_min percent of it at a full load (the
//            speed after the take-off, in PlayerPostThink; gravity stays as it is, the vacuum maps set it)
//   stunts   from arp_h9_carry_stunts percent none starts: +alt1 is taken out of his commands (FM_CmdStart) but standing still, where it is bullet time, and
//            the physics key h9ns 1 tells the game library (reTS, mp.dll change 69) to start no stunt, the wheel flip of a double tap of jump among them
//   falls    from arp_h9_carry_fall percent a fall hurts more, to arp_h9_carry_fall_max percent at a full load (DMG_FALL; with arp_falldamage 0 nothing falls)
//   noise    from arp_h9_carry_noise percent his gear rattles while he walks or runs (sound\h9\carry\rattle1-3.wav), heard by everybody near
//   limit    at a full load ARP_Inventory takes nothing more for him (H9Carry_Room): a pick-up leaves the rest on the floor, a shop takes no money, a
//            container, a trade, a search and a crafting bench refuse, "Too heavy to carry." (arp_h9_carry_limit 0: no limit, the rest stays)
// A mech's pilot (ARP_H9Mech), a player in a vehicle and the dead carry nothing that counts here.
//
// SHOWN: a row "Carry <load>/<capacity> kg" in the Needs panel (the second HUD), its bar the load, "Too heavy" under it at a full load (arp_h9_carry_hud); say
// /carry lists the heaviest things he carries and what makes his capacity. Admins: arp_h9_carry_show <player>, arp_h9_carry_reload.

#define MAX_KINDS     2048               // the item numbers a weight is kept for (ARP_Inventory's INV_MAX_KINDS is 2047)
#define MAX_RULES     256                // lines of weights.ini
#define WEAPONS       46                 // TS's weapons, 0 to 45 (TSW_MININGLASER)
#define TICK          0.25
#define FULL_EVERY    30.0               // seconds between two counts from the start
#define STRENGTH_EVERY 10.0
#define MOVING        90.0               // units a second on the ground: he walks
#define TASK_TICK     61000
#define STR_BACKOFF   60.0               // seconds nothing is tried again after the database failed
#define STR_MAX       100000             // the most Strength points kept

#define STR_SQL_TABLE_SQLITE "CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),strength INT(11),UNIQUE (authid))"
#define STR_SQL_TABLE_MYSQL  "CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),strength INT(11),UNIQUE KEY (authid))"
#define STR_SQL_READ         "SELECT strength FROM %s WHERE authid='%s'"
#define STR_SQL_PUT_SQLITE   "INSERT OR REPLACE INTO %s (authid,strength) VALUES ('%s',%d)"
#define STR_SQL_PUT_MYSQL    "REPLACE INTO %s (authid,strength) VALUES ('%s',%d)"

// the gun classes, the "@" lines of weights.ini
enum
{
	GC_NONE = 0,
	GC_HANDGUN,
	GC_HANDGUN_PAIR,
	GC_SMG,
	GC_SMG_PAIR,
	GC_SHOTGUN,
	GC_RIFLE,
	GC_MACHINEGUN,
	GC_BARRETT,
	GC_MININGLASER,
	GC_KNIFE,
	GC_KATANA,
	GC_GRENADE,
	GC_COUNT
}

new const GC_KEY[GC_COUNT][] = {"","@handgun","@handgun_pair","@smg","@smg_pair","@shotgun","@rifle","@machinegun","@barrett","@mininglaser","@knife","@katana","@grenade"}
// grams of each class when weights.ini does not say
new const GC_GRAMS[GC_COUNT] = {0,1000,2000,2500,5000,3500,3500,10000,10000,6000,300,1500,400}

// the class of each TS weapon (tsconst.inc: TSW_*)
new const W_CLASS[WEAPONS] =
{
	GC_NONE,          // 0 kung fu
	GC_HANDGUN,       // 1 Glock 18
	GC_HANDGUN,       // 2 Beretta
	GC_SMG,           // 3 Mini-Uzi
	GC_SHOTGUN,       // 4 Benelli M3
	GC_RIFLE,         // 5 M4A1
	GC_SMG,           // 6 MP5SD
	GC_SMG,           // 7 MP5K
	GC_HANDGUN_PAIR,  // 8 akimbo Berettas
	GC_HANDGUN,       // 9 MK23
	GC_HANDGUN_PAIR,  // 10 akimbo MK23s
	GC_SHOTGUN,       // 11 USAS-12
	GC_HANDGUN,       // 12 Desert Eagle
	GC_RIFLE,         // 13 AK-47
	GC_HANDGUN,       // 14 Five-seveN
	GC_RIFLE,         // 15 AUG
	GC_SMG_PAIR,      // 16 akimbo Uzis
	GC_SMG,           // 17 Skorpion
	GC_BARRETT,       // 18 Barrett M82A1
	GC_SMG,           // 19 MP7
	GC_SHOTGUN,       // 20 SPAS-12
	GC_HANDGUN_PAIR,  // 21 Golden Colts
	GC_HANDGUN,       // 22 Glock 20
	GC_SMG,           // 23 UMP
	GC_GRENADE,       // 24 M61 grenade
	GC_KNIFE,         // 25 combat knife
	GC_SHOTGUN,       // 26 Mossberg 500
	GC_RIFLE,         // 27 M16A4
	GC_HANDGUN,       // 28 Ruger MK1
	GC_NONE,          // 29 C4, the briefcase
	GC_HANDGUN_PAIR,  // 30 akimbo Five-seveNs
	GC_HANDGUN,       // 31 Raging Bull
	GC_MACHINEGUN,    // 32 M60E3
	GC_SHOTGUN,       // 33 sawed-off
	GC_KATANA,        // 34 katana
	GC_KNIFE,         // 35 seal knife
	GC_HANDGUN,       // 36 Contender
	GC_SMG_PAIR,      // 37 akimbo Skorpions
	GC_KNIFE,         // 38 throwing knife
	GC_SMG,           // 39 PPSh-41
	GC_RIFLE,         // 40 laser rifle
	GC_NONE,          // 41 the mech's rocket launcher
	GC_MACHINEGUN,    // 42 red laser MG42
	GC_HANDGUN,       // 43 smart pistol
	GC_SMG,           // 44 smart SMG
	GC_MININGLASER    // 45 mining laser
}

new const SND_RATTLE[][] = {"h9/carry/rattle1.wav","h9/carry/rattle2.wav","h9/carry/rattle3.wav"}

// the cvars
new p_On
new p_Base
new p_PackSmall
new p_PackLarge
new p_Uniform
new p_Suit
new p_Spice
new p_Strength
new p_StrengthMax
new p_Default
new p_Slow
new p_SlowMin
new p_Jump
new p_JumpMin
new p_Stunts
new p_Fall
new p_FallMax
new p_Noise
new p_NoiseVol
new p_Limit
new p_Hud
new p_FallDamage

// the items
new g_Small
new g_Large

// weights.ini: a rule's words and its grams; the classes' grams
new g_RuleKey[MAX_RULES][40]
new g_RuleLen[MAX_RULES]
new g_RuleG[MAX_RULES]
new g_Rules
new g_ClassG[GC_COUNT]
new g_DefaultG                                    // arp_h9_carry_default as it was read, in grams
new Float:g_DefaultRead

// what is known of each item: its grams (-1: not worked out), the hash of the key it was worked out for (gear's numbers are given again), its TS weapon (-1: not asked)
new g_KG[MAX_KINDS]
new g_KHash[MAX_KINDS]
new g_KWeap[MAX_KINDS]

// each player
new g_ItemG[MAX_PLAYERS + 1]                      // what his items weigh, grams
new g_GearGun[MAX_PLAYERS + 1][WEAPONS]           // items of his that are the adventure's gear of each weapon (they stand for that weapon in his hands)
new g_GunG[MAX_PLAYERS + 1]                       // the guns in his hands no item stands for, grams
new g_CapG[MAX_PLAYERS + 1]                       // his capacity, grams
new g_Load[MAX_PLAYERS + 1]                       // the load, thousandths of the capacity
new bool:g_Skip[MAX_PLAYERS + 1]                  // a mech's pilot, in a vehicle, dead, not ready, or the carry is off
new bool:g_Spice[MAX_PLAYERS + 1]
new g_StrengthKg[MAX_PLAYERS + 1]                 // what msscript said of his Strength, already as kg (whole)
new g_WornKind[MAX_PLAYERS + 1]                   // ARP_Uniforms: 0 nothing, 1 a faction's uniform, 2 a space suit, 3 clothes of his own
new Float:g_SpeedSet[MAX_PLAYERS + 1]             // the Speed_Mul this plugin has set for him (1.0: none)
new g_NoStunt[MAX_PLAYERS + 1]                    // what the physics key h9ns says: 1, 0, -1 not set yet
new bool:g_JumpUp[MAX_PLAYERS + 1]                // he takes off from the ground in this command
new Float:g_FullAt[MAX_PLAYERS + 1]
new Float:g_StrengthAt[MAX_PLAYERS + 1]
new Float:g_NoiseAt[MAX_PLAYERS + 1]
new Float:g_CutAt[MAX_PLAYERS + 1]                // H9Carry_Room refused him something at this time
new bool:g_HaveSound

// the Strength kept: the points of the character in play, as an adventure map last said them
new g_StrPts[MAX_PLAYERS + 1]                     // -1: none known
new bool:g_StrDirty[MAX_PLAYERS + 1]              // changed since his row was last written
new g_StrKey[MAX_PLAYERS + 1][36]                 // the key of the character they are of
new g_StrKnown[MAX_PLAYERS + 1]                   // 0: his row has not been read; 1: asked for; 2: read (or he has none), or the central character's data gave it
new g_StrSeq[MAX_PLAYERS + 1]                     // a new number for every character he takes
new bool:g_StrCentral[MAX_PLAYERS + 1]            // his central character's data holds it, and the table is not written for him
new g_StrSeenSeq[MAX_PLAYERS + 1]                 // the last read of msscript: under which g_StrSeq, and what it said (-1 nothing)
new g_StrSeen[MAX_PLAYERS + 1]
new g_StrTable[64]
new g_StrMade
new Float:g_StrFailUntil

public plugin_precache()
{
	g_HaveSound = true
	for(new i;i < sizeof(SND_RATTLE);i++)
	{
		new path[96]
		formatex(path,charsmax(path),"sound/%s",SND_RATTLE[i])
		if(file_exists(path,true))
			precache_sound(SND_RATTLE[i])
		else
		{
			g_HaveSound = false
			log_amx("[ARP] carry: %s is missing: a heavy load is not heard",path)
		}
	}
}

public plugin_init()
{
	register_plugin("ARP - H9 Carry","1.0","HAVOC 9")

	// 1: carry weight (the load, its effects, the backpacks). 0: none, stock Apollo RP (the backpacks are registered at the next map)
	p_On = register_cvar("arp_h9_carry","0")
	// the kg everybody can carry
	p_Base = register_cvar("arp_h9_carry_base","30")
	// the kg a backpack adds (only the best one he carries counts), a faction uniform worn, the space suit worn
	p_PackSmall = register_cvar("arp_h9_carry_backpack_small","10")
	p_PackLarge = register_cvar("arp_h9_carry_backpack_large","20")
	p_Uniform = register_cvar("arp_h9_carry_uniform","5")
	p_Suit = register_cvar("arp_h9_carry_suit","10")
	// percent more capacity while he is on Spice
	p_Spice = register_cvar("arp_h9_carry_spice","20")
	// kg for each point of his msscript character's Strength (on a roleplay map the Strength it last had on an adventure map), and the most it adds
	p_Strength = register_cvar("arp_h9_carry_strength","1")
	p_StrengthMax = register_cvar("arp_h9_carry_strength_max","20")
	// kg of an item weights.ini says nothing of
	p_Default = register_cvar("arp_h9_carry_default","0.3")
	// the load (percent of the capacity) from which he is slower, and his speed at a full load (percent)
	p_Slow = register_cvar("arp_h9_carry_slow","50")
	p_SlowMin = register_cvar("arp_h9_carry_slow_min","70")
	// the load from which his jumps are lower, and the upward speed of a jump at a full load (percent)
	p_Jump = register_cvar("arp_h9_carry_jump","75")
	p_JumpMin = register_cvar("arp_h9_carry_jump_min","70")
	// the load from which no stunt starts (101 or more: stunts always)
	p_Stunts = register_cvar("arp_h9_carry_stunts","90")
	// the load from which a fall hurts more, and how much a fall hurts at a full load (percent)
	p_Fall = register_cvar("arp_h9_carry_fall","50")
	p_FallMax = register_cvar("arp_h9_carry_fall_max","150")
	// the load from which his gear rattles as he moves (101 or more: never), and how loud (percent)
	p_Noise = register_cvar("arp_h9_carry_noise","75")
	p_NoiseVol = register_cvar("arp_h9_carry_noise_volume","60")
	// 1: at a full load nothing more is taken (a pick-up, a purchase, a container, a trade, crafting). 0: the load only slows him
	p_Limit = register_cvar("arp_h9_carry_limit","1")
	// 1: the row "Carry" in the Needs panel
	p_Hud = register_cvar("arp_h9_carry_hud","1")

	register_forward(FM_CmdStart,"fw_CmdStart")
	register_forward(FM_PlayerPreThink,"fw_PreThink")
	register_forward(FM_PlayerPostThink,"fw_PostThink")
	RegisterHam(Ham_TakeDamage,"player","PlayerHurt")
	RegisterHam(Ham_Spawn,"player","PlayerSpawn",1)
	RegisterHam(Ham_Killed,"player","PlayerKilled",1)

	ARP_RegisterChat("/carry","CmdCarry","- what you carry: its weight, the heaviest things and what you can carry")
	register_concmd("arp_h9_carry_show","CmdShow",ADMIN_KICK,"<player> - what a player carries and can carry")
	register_srvcmd("arp_h9_carry_reload","CmdReload",_,"- reads configs\arp\weights.ini again")

	arrayset(g_KG,-1,MAX_KINDS)
	arrayset(g_KWeap,-1,MAX_KINDS)
	weights_read()

	set_task(TICK,"Tick",TASK_TICK,_,_,"b")
}

public plugin_cfg()
	p_FallDamage = get_cvar_pointer("arp_falldamage")

public ARP_Init()
{
	ARP_RegisterPlugin("H9 Carry","1.0","HAVOC 9","Carry weight: what a player carries slows him, and he can carry so much")
	ARP_RegisterEvent("HUD_Render","EventHudRender")
	ARP_RegisterEvent("Player_Ready","EventPlayerReady")
	ARP_RegisterEvent("Player_Save","EventPlayerSave")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason
	remove_task(TASK_TICK)
	pause("d")
}

public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_carry",0))
		return

	// they count while he carries them: there is nothing to put on
	g_Small = ARP_RegisterItem("Small Backpack","_Backpack","A small canvas backpack. While you carry it you can carry more.",0)
	g_Large = ARP_RegisterItem("Large Backpack","_Backpack","A large framed backpack. Carry it and you can carry a lot more.",0)
}

public _Backpack(id,ItemId)
{
	new kg = ItemId == g_Large ? get_pcvar_num(p_PackLarge) : get_pcvar_num(p_PackSmall)
	if(!carry_on())
		ARP_ClientPrint(id,"A backpack. Nothing here weighs anything.")
	else if(best_pack(id) != ItemId)
		ARP_ClientPrint(id,"You carry a better backpack: only the best one counts.")
	else
		ARP_ClientPrint(id,"While you carry it you can carry %d kg more. Say /carry to see your load.",kg)

	return PLUGIN_HANDLED
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------ weights.ini

public CmdReload()
{
	weights_read()
	arrayset(g_KG,-1,MAX_KINDS)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		g_FullAt[id] = 0.0

	server_print("[ARP] carry: weights.ini read again: %d rules",g_Rules)
	return PLUGIN_HANDLED
}

// kg as written ("2", "0.4", "1.25") into grams
grams_of(const text[])
	return max(0,floatround(str_to_float(text) * 1000.0))

weights_read()
{
	g_Rules = 0
	for(new c = 1;c < GC_COUNT;c++)
		g_ClassG[c] = GC_GRAMS[c]

	new path[128]
	get_configsdir(path,charsmax(path))
	add(path,charsmax(path),"/arp/weights.ini")

	new fp = fopen(path,"rt")
	if(!fp)
	{
		log_amx("[ARP] carry: %s is missing: every item weighs arp_h9_carry_default",path)
		return
	}

	new line[160],key[64],value[24],bad
	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '#' || (line[0] == '/' && line[1] == '/'))
			continue

		new eq = contain(line,"=")
		if(eq < 1)
		{
			bad++
			continue
		}

		copy(value,charsmax(value),line[eq + 1])
		line[eq] = 0
		copy(key,charsmax(key),line)
		trim(key)
		trim(value)
		remove_quotes(key)
		if(!key[0] || !value[0] || !(isdigit(value[0]) || value[0] == '.'))
		{
			bad++
			continue
		}

		if(key[0] == '@')
		{
			new c = 1
			while(c < GC_COUNT && !equali(key,GC_KEY[c]))
				c++
			if(c < GC_COUNT)
				g_ClassG[c] = grams_of(value)
			else
				bad++
			continue
		}

		if(g_Rules >= MAX_RULES)
		{
			bad++
			continue
		}

		copy(g_RuleKey[g_Rules],charsmax(g_RuleKey[]),key)
		g_RuleLen[g_Rules] = strlen(g_RuleKey[g_Rules])
		g_RuleG[g_Rules] = grams_of(value)
		g_Rules++
	}
	fclose(fp)

	if(bad)
		log_amx("[ARP] carry: weights.ini has %d line%s that %s not read",bad,bad == 1 ? "" : "s",bad == 1 ? "was" : "were")
}

bool:is_word_char(c)
	return isalnum(c) || c == '_' || c == '.' || c == '-'

// the rule's words stand in the name as whole words (no letter or digit just before or after them)
bool:has_words(const name[],const words[],wlen)
{
	new from,len = strlen(name)
	while(from + wlen <= len)
	{
		new at = containi(name[from],words)
		if(at < 0)
			return false

		at += from
		new bool:before = at == 0 || !is_word_char(name[at - 1])
		new bool:after = at + wlen >= len || !is_word_char(name[at + wlen])
		if(before && after)
			return true

		from = at + 1
	}

	return false
}

// grams of an item by its name: its own line, else the longest rule its name holds as words, else the default
grams_by_name(const name[])
{
	new best = -1
	for(new r;r < g_Rules;r++)
		if(equali(name,g_RuleKey[r]))
			return g_RuleG[r]

	for(new r;r < g_Rules;r++)
		if((best < 0 || g_RuleLen[r] > g_RuleLen[best]) && has_words(name,g_RuleKey[r],g_RuleLen[r]))
			best = r

	return best >= 0 ? g_RuleG[best] : default_grams()
}

default_grams()
{
	if(get_gametime() >= g_DefaultRead || g_DefaultRead > get_gametime() + 2.0)
	{
		g_DefaultG = max(0,floatround(get_pcvar_float(p_Default) * 1000.0))
		g_DefaultRead = get_gametime() + 1.0
	}

	return g_DefaultG
}

key_hash(const key[])
{
	new h = 5381
	for(new i;key[i];i++)
		h = ((h << 5) + h) ^ key[i]

	return h
}

// the TS weapon an item is: Apollo RP's gun item or the adventure's gear of a gun; 0 for any other (ARP_TS, H9_WeaponOfItem)
kind_weapon(kind)
{
	if(kind < 1 || kind >= MAX_KINDS)
		return 0

	if(g_KWeap[kind] < 0)
	{
		g_KWeap[kind] = 0
		if(runs("ARP_TS.amxx") && callfunc_begin("H9_WeaponOfItem","ARP_TS.amxx") == 1)
		{
			callfunc_push_int(kind)
			new w = callfunc_end()
			g_KWeap[kind] = (w > 0 && w < WEAPONS) ? w : 0
		}
	}

	return g_KWeap[kind]
}

// grams of one of an item; a gun's item weighs its class
kind_grams(kind)
{
	if(kind < 1 || kind >= MAX_KINDS || !ARP_ValidItemId(kind))
		return 0

	new key[72],hash
	ARP_GetItemKey(kind,key,charsmax(key))
	hash = key_hash(key)
	if(g_KG[kind] >= 0 && g_KHash[kind] == hash)
		return g_KG[kind]

	g_KHash[kind] = hash
	g_KWeap[kind] = -1
	new w = kind_weapon(kind)
	if(w > 0 && W_CLASS[w] != GC_NONE)
		g_KG[kind] = g_ClassG[W_CLASS[w]]
	else
	{
		new name[64]
		ARP_GetItemName(kind,name,charsmax(name))
		g_KG[kind] = grams_by_name(name)
	}

	return g_KG[kind]
}

// a gear item of a gun (not Apollo RP's own item of that weapon): it stands for the gun in his hands
bool:kind_gear_gun(kind,w)
{
	if(w < 1)
		return false

	if(!runs("ARP_TS.amxx") || callfunc_begin("H9_WeaponItem","ARP_TS.amxx") != 1)
		return false

	callfunc_push_int(w)

	return callfunc_end() != kind
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------ the load

bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

bool:carry_on()
	return get_pcvar_num(p_On) != 0

bool:limit_on()
	return carry_on() && get_pcvar_num(p_Limit) != 0

// his items counted from the start
items_count(id)
{
	new total
	arrayset(g_GearGun[id],0,WEAPONS)
	for(new kind = 1;kind < MAX_KINDS && ARP_ValidItemId(kind);kind++)
	{
		new n = ARP_GetUserItemNum(id,kind)
		if(n < 1)
			continue

		total += n * kind_grams(kind)
		new w = kind_weapon(kind)
		if(w > 0 && kind_gear_gun(kind,w))
			g_GearGun[id][w] += n
	}

	g_ItemG[id] = total
	g_FullAt[id] = get_gametime() + FULL_EVERY
}

// a count changed (ARP_Core, every change)
public ARP_H9_ItemCount(id,itemid,old,num)
{
	if(id < 1 || id > MAX_PLAYERS || itemid < 1 || itemid >= MAX_KINDS || old == num)
		return

	g_ItemG[id] = max(0,g_ItemG[id] + (num - old) * kind_grams(itemid))
	new w = kind_weapon(itemid)
	if(w > 0 && kind_gear_gun(itemid,w))
		g_GearGun[id][w] = max(0,g_GearGun[id][w] + num - old)
}

// the guns in his hands no item of his stands for: TS's own, the gear's stand in its items and a gun its item holds (ARP_H9Guns) is in its item
guns_count(id)
{
	new total,info[TSWS_SIZE],bool:guns = runs("ARP_H9Guns.amxx")
	if(is_user_alive(id))
		for(new w = 1;w < WEAPONS;w++)
		{
			if(W_CLASS[w] == GC_NONE || g_GearGun[id][w] > 0 || !ts_weaponstate(id,w,info))
				continue

			if(guns && callfunc_begin("H9Guns_HeldItem","ARP_H9Guns.amxx") == 1)
			{
				callfunc_push_int(id)
				callfunc_push_int(w)
				if(callfunc_end() > 0)
					continue
			}

			total += g_ClassG[W_CLASS[w]]
		}

	g_GunG[id] = total
}

// the best backpack he carries
best_pack(id)
{
	if(g_Large && ARP_GetUserItemNum(id,g_Large) > 0)
		return g_Large
	if(g_Small && ARP_GetUserItemNum(id,g_Small) > 0)
		return g_Small

	return 0
}

// what he wears (ARP_Uniforms, H9_UniformWornKind): 0 nothing, 1 a faction's uniform, 2 a space suit, 3 clothes of his own
worn_kind(id)
{
	if(!runs("ARP_Uniforms.amxx") || callfunc_begin("H9_UniformWornKind","ARP_Uniforms.amxx") != 1)
		return 0

	callfunc_push_int(id)

	return callfunc_end()
}

bool:adventure_map()
	return cvar_exists("arp_h9_adventure_on") && get_cvar_num("arp_h9_adventure_on") >= 1

// his msscript character's Strength now, on an adventure map; -1 when msscript does not say it (no character in play, no msscript)
strength_live(id)
{
	if(!cvar_exists("msscript_skill_got"))
		return -1

	set_cvar_num("msscript_skill_got",-1)
	server_cmd("msscript_stat %d Strength",id)
	server_exec()

	new got = get_cvar_num("msscript_skill_got")

	return got >= 0 ? min(got,STR_MAX) : -1
}

// the Strength that counts: on an adventure map what msscript says now (and it is kept), elsewhere what was kept of the character in play; 0 for none
strength_of(id)
{
	if(adventure_map())
	{
		new got = strength_live(id)
		if(got >= 0)
			str_seen(id,got)
		else
			g_StrSeen[id] = -1

		return max(got,0)
	}

	return g_StrKnown[id] == 2 ? max(g_StrPts[id],0) : 0
}

capacity_of(id)
{
	new Float:kg = get_pcvar_float(p_Base),pack = best_pack(id)
	if(pack)
		kg += float(pack == g_Large ? get_pcvar_num(p_PackLarge) : get_pcvar_num(p_PackSmall))
	if(g_WornKind[id] == 1)
		kg += float(get_pcvar_num(p_Uniform))
	else if(g_WornKind[id] == 2)
		kg += float(get_pcvar_num(p_Suit))
	kg += float(g_StrengthKg[id])
	if(g_Spice[id])
		kg *= 1.0 + float(max(get_pcvar_num(p_Spice),0)) / 100.0

	return max(1000,floatround(kg * 1000.0))
}

// a mech's pilot, a player in a vehicle (a func_vehicle, a rally car) and the dead carry nothing that counts
bool:skipped(id)
{
	if(!carry_on() || !is_user_alive(id) || is_user_bot(id) || !ARP_PlayerReady(id))
		return true

	if(pev(id,pev_flags) & FL_ONTRAIN)
		return true

	new rally[8]
	engfunc(EngFunc_GetPhysicsKeyValue,id,"rally",rally,charsmax(rally))
	if(str_to_num(rally) > 0)
		return true

	if(runs("ARP_H9Mech.amxx") && callfunc_begin("H9Mech_Piloting","ARP_H9Mech.amxx") == 1)
	{
		callfunc_push_int(id)
		if(callfunc_end())
			return true
	}

	return false
}

weight_of(id)
	return g_ItemG[id] + g_GunG[id]

// the percent a threshold cvar gives, as thousandths of the load
permille(pcvar)
	return clamp(get_pcvar_num(pcvar),0,1000) * 10

// from 1.0 at the load "from" to "at_full" at a full load, and so on past it
Float:scale_of(load,from,Float:at_full)
{
	if(load <= from)
		return 1.0
	if(from >= 1000)
		return 1.0

	new Float:t = floatmin(float(load - from) / float(1000 - from),1.0)

	return 1.0 + (at_full - 1.0) * t
}

public Tick()
{
	new Float:now = get_gametime()
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id))
			continue

		// a row of the Strength kept that could not be read is asked for again (after STR_BACKOFF)
		if(!g_StrKnown[id] && g_StrKey[id][0] && !g_StrCentral[id])
			str_ask(id)

		g_Skip[id] = skipped(id)
		if(g_Skip[id])
		{
			g_Load[id] = 0
			effects_off(id)
			continue
		}

		if(now >= g_FullAt[id] || g_FullAt[id] > now + FULL_EVERY + 1.0)
		{
			items_count(id)
			g_WornKind[id] = worn_kind(id)
		}
		if(now >= g_StrengthAt[id] || g_StrengthAt[id] > now + STRENGTH_EVERY + 1.0)
		{
			new Float:kg = float(strength_of(id)) * get_pcvar_float(p_Strength)
			g_StrengthKg[id] = clamp(floatround(kg,floatround_floor),0,max(0,get_pcvar_num(p_StrengthMax)))
			g_WornKind[id] = worn_kind(id)
			g_StrengthAt[id] = now + STRENGTH_EVERY
		}

		guns_count(id)
		g_CapG[id] = capacity_of(id)
		g_Load[id] = weight_of(id) * 1000 / g_CapG[id]

		effects_on(id,now)
	}
}

effects_on(id,Float:now)
{
	new load = g_Load[id]

	// speed
	new Float:speed = scale_of(load,permille(p_Slow),float(clamp(get_pcvar_num(p_SlowMin),10,100)) / 100.0)
	speed_set(id,speed)

	// stunts
	stunt_set(id,load >= permille(p_Stunts) ? 1 : 0)

	// the rattle of his gear while he moves on the ground
	if(g_HaveSound && load >= permille(p_Noise) && now >= g_NoiseAt[id] && (pev(id,pev_flags) & FL_ONGROUND))
	{
		new Float:vel[3]
		pev(id,pev_velocity,vel)
		new Float:moving = floatsqroot(vel[0] * vel[0] + vel[1] * vel[1])
		if(moving >= MOVING)
		{
			new Float:vol = floatclamp(float(get_pcvar_num(p_NoiseVol)) / 100.0,0.05,1.0)
			// louder with more on him, up to the cvar's at a full load
			vol *= floatclamp(0.6 + 0.4 * float(load - permille(p_Noise)) / float(max(1000 - permille(p_Noise),1)),0.6,1.0)
			emit_sound(id,CHAN_STATIC,SND_RATTLE[random(sizeof(SND_RATTLE))],vol,ATTN_NORM,0,random_num(92,108))
			// faster as he runs: about every step and a half
			g_NoiseAt[id] = now + floatclamp(140.0 / moving,0.45,1.4)
		}
	}
}

effects_off(id)
{
	speed_set(id,1.0)
	stunt_set(id,0)
	g_JumpUp[id] = false
}

speed_set(id,Float:speed)
{
	if(floatabs(speed - g_SpeedSet[id]) < 0.01)
		return

	if(!is_user_connected(id))
		return

	ARP_SetUserSpeed(id,Speed_None)
	if(speed < 0.995)
		ARP_SetUserSpeed(id,Speed_Mul,speed)

	g_SpeedSet[id] = speed < 0.995 ? speed : 1.0
}

stunt_set(id,on)
{
	if(g_NoStunt[id] == on || !is_user_connected(id))
		return

	engfunc(EngFunc_SetPhysicsKeyValue,id,"h9ns",on ? "1" : "0")
	g_NoStunt[id] = on
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------ the game's hooks

// no stunt key above arp_h9_carry_stunts: standing still on the ground it is bullet time, and stays
public fw_CmdStart(id,uc,seed)
{
	if(id < 1 || id > MAX_PLAYERS || g_NoStunt[id] != 1 || !is_user_alive(id))
		return FMRES_IGNORED

	new buttons = get_uc(uc,UC_Buttons)
	if(!(buttons & IN_ALT1))
		return FMRES_IGNORED

	new Float:vel[3]
	pev(id,pev_velocity,vel)
	if((pev(id,pev_flags) & FL_ONGROUND) && vel[0] * vel[0] + vel[1] * vel[1] < 80.0 * 80.0 && !(buttons & IN_JUMP))
		return FMRES_IGNORED

	set_uc(uc,UC_Buttons,buttons & ~IN_ALT1)

	return FMRES_HANDLED
}

// a jump from the ground: pmove gives the upward speed between the two thinks
public fw_PreThink(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return FMRES_IGNORED

	g_JumpUp[id] = false
	if(g_Skip[id] || !carry_on() || g_Load[id] <= permille(p_Jump))
		return FMRES_IGNORED

	new buttons = pev(id,pev_button),old = pev(id,pev_oldbuttons)
	if((buttons & IN_JUMP) && !(old & IN_JUMP) && (pev(id,pev_flags) & FL_ONGROUND) && pev(id,pev_waterlevel) < 2)
		g_JumpUp[id] = true

	return FMRES_IGNORED
}

public fw_PostThink(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_JumpUp[id])
		return FMRES_IGNORED

	g_JumpUp[id] = false
	if(!is_user_alive(id) || (pev(id,pev_flags) & FL_ONGROUND))
		return FMRES_IGNORED

	new Float:vel[3]
	pev(id,pev_velocity,vel)
	if(vel[2] <= 0.0)
		return FMRES_IGNORED

	vel[2] *= scale_of(g_Load[id],permille(p_Jump),float(clamp(get_pcvar_num(p_JumpMin),10,100)) / 100.0)
	set_pev(id,pev_velocity,vel)

	return FMRES_IGNORED
}

// a fall hurts more under a load (with arp_falldamage 0 the core lets nobody fall hard: nothing comes here)
public PlayerHurt(id,inflictor,attacker,Float:damage,bits)
{
	if(!(bits & DMG_FALL) || id < 1 || id > MAX_PLAYERS || g_Skip[id] || !carry_on() || (p_FallDamage && !get_pcvar_num(p_FallDamage)))
		return HAM_IGNORED

	new Float:f = scale_of(g_Load[id],permille(p_Fall),float(clamp(get_pcvar_num(p_FallMax),100,500)) / 100.0)
	if(f <= 1.0)
		return HAM_IGNORED

	SetHamParamFloat(4,damage * f)

	return HAM_HANDLED
}

public PlayerSpawn(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
	{
		g_FullAt[id] = 0.0
		g_JumpUp[id] = false
	}
}

public PlayerKilled(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
	{
		g_Load[id] = 0
		effects_off(id)
	}
}

public client_putinserver(id)
{
	player_reset(id)
	str_forget(id)
	g_StrKey[id][0] = 0
	g_StrCentral[id] = false
}

public client_disconnected(id)
	player_reset(id)

player_reset(id)
{
	g_ItemG[id] = 0
	g_GunG[id] = 0
	g_CapG[id] = 0
	g_Load[id] = 0
	g_Skip[id] = true
	g_Spice[id] = false
	g_StrengthKg[id] = 0
	g_WornKind[id] = 0
	g_SpeedSet[id] = 1.0
	g_NoStunt[id] = -1
	g_JumpUp[id] = false
	g_FullAt[id] = 0.0
	g_StrengthAt[id] = 0.0
	g_NoiseAt[id] = 0.0
	g_CutAt[id] = -1.0
	arrayset(g_GearGun[id],0,WEAPONS)
}

public EventPlayerReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS)
		return PLUGIN_CONTINUE

	g_FullAt[id] = 0.0
	g_StrengthAt[id] = 0.0
	// what msscript said before counts no more: the next value is said twice for this character first
	g_StrSeen[id] = -1
	if(g_StrCentral[id])
		return PLUGIN_CONTINUE

	// his character's row is read; the same character again keeps what it has (a row that could not be read is asked for again by Tick)
	new key[36]
	str_key(id,key,charsmax(key))
	if(equal(key,g_StrKey[id]))
		return PLUGIN_CONTINUE

	str_forget(id)
	copy(g_StrKey[id],charsmax(g_StrKey[]),key)
	str_ask(id)

	return PLUGIN_CONTINUE
}

// ARP_Core saves the character (every arp_save_interval seconds, when he leaves, at a map change, when the character is let go): his row is written with it
public EventPlayerSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	str_save(Data[0])
	return PLUGIN_CONTINUE
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------ the Strength kept

// msscript said his Strength on an adventure map: kept when it said the same for the same character the time before (a character just taken may still
// stand beside the record of the one before for a moment), and written with his next save when it changed
str_seen(id,pts)
{
	if(g_StrSeenSeq[id] != g_StrSeq[id] || g_StrSeen[id] != pts)
	{
		g_StrSeenSeq[id] = g_StrSeq[id]
		g_StrSeen[id] = pts
		return
	}

	// a local character only under the key ARP has him under now, and only when that record is the msscript character's (ARP_H9Chars)
	if(!g_StrCentral[id])
	{
		new key[36]
		str_key(id,key,charsmax(key))
		if(!key[0] || !equal(key,g_StrKey[id]) || !chars_settled(id))
			return
	}

	if(g_StrPts[id] != pts)
	{
		g_StrPts[id] = pts
		g_StrDirty[id] = true
	}
	// what was said here stands over a row still asked for
	g_StrKnown[id] = 2
}

// ARP_H9Chars: the record ARP has him under is that of the msscript character in play (1 where that plugin does not run)
bool:chars_settled(id)
{
	if(!runs("ARP_H9Chars.amxx") || callfunc_begin("H9Chars_Settled","ARP_H9Chars.amxx") != 1)
		return true

	callfunc_push_int(id)

	return callfunc_end() != 0
}

// nothing kept, and his row not read
str_forget(id)
{
	g_StrPts[id] = -1
	g_StrDirty[id] = false
	g_StrKnown[id] = 0
	g_StrSeq[id]++
	g_StrSeen[id] = -1
	g_StrengthAt[id] = 0.0
}

// the key of his character, the one ARP keeps his rows under; none for a bot and an authid ARP keeps no character under (as ARP_H9PiecePay's cap_key)
str_key(id,key[],len)
{
	key[0] = 0
	if(!is_user_connected(id) || is_user_bot(id))
		return

	new authid[36]
	get_user_authid(id,authid,charsmax(authid))
	ARP_GetUserKey(id,key,len)
	if(equal(key,authid) && (containi(key,"PENDING") != -1 || containi(key,"LAN") != -1 || equali(key,"STEAM_0:0") || containi(key,"UNKNOWN") != -1))
		key[0] = 0
}

str_db_fail(const what[],const why[])
{
	if(get_gametime() >= g_StrFailUntil)
		log_amx("[ARP] carry: the database failed (%s: %s): the Strength of the characters is not read or stored for now",what,why)
	g_StrFailUntil = get_gametime() + STR_BACKOFF
}

// the table, made once: arp_h9_strength, and for a map whose users table is not arp_users that table's name after it
bool:str_db_table()
{
	if(g_StrMade)
		return true

	new users[64]
	ARP_GetTable(USERS,users,charsmax(users))
	copy(g_StrTable,charsmax(g_StrTable),"arp_h9_strength")
	if(!equali(users,"arp_users"))
	{
		new n = strlen(g_StrTable)
		g_StrTable[n++] = '_'
		for(new i;users[i] && n < charsmax(g_StrTable);i++)
		{
			new c = users[i]
			if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')
				g_StrTable[n++] = c
		}
		g_StrTable[n] = 0
	}

	new err,msg[128],Handle:db = SQL_Connect(ARP_SqlHandle(),err,msg,charsmax(msg))
	if(db == Empty_Handle || err)
	{
		str_db_fail("connect",msg)
		return false
	}
	new query[300]
	formatex(query,charsmax(query),ARP_SqlMode() == MYSQL ? STR_SQL_TABLE_MYSQL : STR_SQL_TABLE_SQLITE,g_StrTable)
	new Handle:st = SQL_PrepareQuery(db,"%s",query),bool:ok = SQL_Execute(st) ? true : false
	if(!ok)
		SQL_QueryError(st,msg,charsmax(msg))
	SQL_FreeHandle(st)
	SQL_FreeHandle(db)
	if(!ok)
	{
		str_db_fail("create",msg)
		return false
	}
	g_StrMade = 1
	return true
}

// only while the carry is on
bool:str_db_ready()
{
	if(!carry_on() || get_gametime() < g_StrFailUntil || ARP_SqlHandle() == Empty_Handle)
		return false
	return str_db_table()
}

// his row is asked for; the answer is StrDbRead
str_ask(id)
{
	if(!g_StrKey[id][0] || g_StrCentral[id] || g_StrKnown[id] || !str_db_ready())
		return

	new key[72],query[200],data[3]
	copy(key,charsmax(key),g_StrKey[id])
	ARP_SqlEscape(key,charsmax(key))
	formatex(query,charsmax(query),STR_SQL_READ,g_StrTable,key)
	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = g_StrSeq[id]
	g_StrKnown[id] = 1
	ARP_CleverQuery(ARP_SqlHandle(),"StrDbRead",query,data,3)
}

public StrDbRead(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || get_user_userid(id) != data[1] || g_StrSeq[id] != data[2] || g_StrKnown[id] != 1)
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		g_StrKnown[id] = 0
		str_db_fail("read",error)
		return PLUGIN_CONTINUE
	}
	g_StrPts[id] = SQL_NumResults(query) > 0 ? clamp(SQL_ReadResult(query,0),0,STR_MAX) : -1
	g_StrKnown[id] = 2
	g_StrengthAt[id] = 0.0
	return PLUGIN_CONTINUE
}

str_save(id)
{
	if(id < 1 || id > MAX_PLAYERS || g_StrKnown[id] != 2 || g_StrCentral[id] || !g_StrDirty[id] || g_StrPts[id] < 0 || !g_StrKey[id][0] || !str_db_ready())
		return

	new key[72],query[220]
	copy(key,charsmax(key),g_StrKey[id])
	ARP_SqlEscape(key,charsmax(key))
	formatex(query,charsmax(query),ARP_SqlMode() == MYSQL ? STR_SQL_PUT_MYSQL : STR_SQL_PUT_SQLITE,g_StrTable,key,g_StrPts[id])
	g_StrDirty[id] = false
	ARP_CleverQuery(ARP_SqlHandle(),"StrDbDone",query)
}

public StrDbDone(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		str_db_fail("write",error)
	return PLUGIN_CONTINUE
}

// ARP_H9Central (callfunc): a central character is in play, and its data's "strength" is this (the points, "" for none)
public H9Central_StrengthLoad(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	str_forget(id)
	g_StrCentral[id] = true
	g_StrKnown[id] = 2
	if(text[0] && is_str_num(text))
		g_StrPts[id] = clamp(str_to_num(text),0,STR_MAX)
	return 0
}

// ... and what to save: 1 and the text, 0 for none (the key is taken out), -1 when this map does not say it (the key is left as it is: only an adventure
// map's msscript knows the Strength)
public H9Central_StrengthGet(id,text[],len)
{
	text[0] = 0
	if(id < 1 || id > MAX_PLAYERS || !g_StrCentral[id] || g_StrKnown[id] != 2 || !adventure_map() || !carry_on())
		return -1
	if(g_StrPts[id] < 0)
		return -1
	if(g_StrPts[id] == 0)
		return 0

	num_to_str(g_StrPts[id],text,len)
	return 1
}

// ... the central character is no longer in play: the player goes on with his local one, whose row is read
public H9Central_StrengthDrop(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	str_forget(id)
	g_StrCentral[id] = false
	g_StrKey[id][0] = 0
	if(is_user_connected(id) && ARP_PlayerReady(id))
	{
		str_key(id,g_StrKey[id],charsmax(g_StrKey[]))
		str_ask(id)
	}
	return 0
}

// ARP_H9Mining: a dose of Spice begins and ends
public ARP_H9_SpiceOn(id,renewed)
{
	#pragma unused renewed
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Spice[id] = true
}

public ARP_H9_SpiceOff(id,dead)
{
	#pragma unused dead
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Spice[id] = false
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------ for ARP_Inventory and the others (callfunc)

// how many of qty of an item his load still takes
public H9Carry_Room(id,item,qty)
{
	if(id < 1 || id > MAX_PLAYERS || qty < 1 || !limit_on() || g_Skip[id] || !g_CapG[id])
		return qty

	new w = kind_grams(item)
	if(w < 1)
		return qty

	new free = g_CapG[id] - weight_of(id)

	// a gun in his hands that no item stands for becomes its item: it is counted already
	new weapon = kind_weapon(item),info[TSWS_SIZE]
	if(weapon > 0 && W_CLASS[weapon] != GC_NONE && g_GearGun[id][weapon] < 1 && is_user_alive(id) && ts_weaponstate(id,weapon,info))
		free += g_ClassG[W_CLASS[weapon]]

	new fit = free < w ? 0 : min(qty,free / w)
	if(fit < qty)
		g_CutAt[id] = get_gametime()

	return fit
}

public H9Carry_Weight(item,num)
	return carry_on() && num > 0 ? kind_grams(item) * num : 0

public H9Carry_Free(id)
{
	if(id < 1 || id > MAX_PLAYERS || !limit_on() || g_Skip[id] || !g_CapG[id])
		return H9CARRY_NOLIMIT

	return g_CapG[id] - weight_of(id)
}

public H9Carry_Load(id)
	return (id < 1 || id > MAX_PLAYERS || g_Skip[id]) ? 0 : g_Load[id]

// the weight refused him what was asked last, in this frame
public H9Carry_Cut(id)
	return (id >= 1 && id <= MAX_PLAYERS && g_CutAt[id] == get_gametime()) ? 1 : 0

// a later trade or crafting worked out the weight itself: ARP_Inventory marks the refusal as the weight's
public H9Carry_MarkCut(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
		g_CutAt[id] = get_gametime()
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------ shown

// kg with one decimal: "22.5"
kg_text(grams,out[],len)
{
	grams = max(grams,0)
	new whole = grams / 1000,tenth = (grams % 1000 + 50) / 100
	if(tenth >= 10)
	{
		whole++
		tenth = 0
	}

	if(tenth)
		formatex(out,len,"%d.%d",whole,tenth)
	else
		formatex(out,len,"%d",whole)
}

// the second HUD: "Carry 22.5/30 kg: 75%", a bar in the Needs panel; "Too heavy" under it at a full load
public EventHudRender(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(Data[1] != HUD_SEC || !carry_on() || !get_pcvar_num(p_Hud) || id < 1 || id > MAX_PLAYERS || g_Skip[id] || !g_CapG[id] || !is_user_alive(id))
		return

	new have[16],can[16],label[40]
	kg_text(weight_of(id),have,charsmax(have))
	kg_text(g_CapG[id],can,charsmax(can))
	formatex(label,charsmax(label),"Carry %s/%s kg",have,can)
	ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_NEED,"%s: %d%%",label,clamp(g_Load[id] / 10,0,100))
	if(g_Load[id] >= 1000 && limit_on())
		ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_STATUS,"Too heavy to carry more")
}

public CmdCarry(id)
{
	if(!is_user_connected(id))
		return PLUGIN_HANDLED

	carry_tell(id,id)

	return PLUGIN_HANDLED
}

public CmdShow(id,level,cid)
{
	if(!cmd_access(id,level,cid,2))
		return PLUGIN_HANDLED

	new arg[33]
	read_argv(1,arg,charsmax(arg))
	new target = cmd_target(id,arg,CMDTARGET_ALLOW_SELF)
	if(target)
		carry_tell(id,target)

	return PLUGIN_HANDLED
}

// to id what target carries: the load and its capacity, then the heaviest things, chat for a player and the console for an admin's look at another
carry_tell(id,target)
{
	new bool:chat = id == target && id > 0,line[160]
	if(!carry_on())
	{
		carry_line(id,chat,"Nothing weighs anything on this server.")
		return
	}

	if(g_Skip[target] || !g_CapG[target])
	{
		carry_line(id,chat,is_user_alive(target) ? "Your load does not count now (a mech, a vehicle, or your character is loading)." : "The dead carry nothing.")
		return
	}

	new have[16],can[16],pack = best_pack(target)
	kg_text(weight_of(target),have,charsmax(have))
	kg_text(g_CapG[target],can,charsmax(can))
	formatex(line,charsmax(line),"You carry %s of %s kg (%d%%).",have,can,g_Load[target] / 10)
	carry_line(id,chat,line)

	new at = formatex(line,charsmax(line),"Capacity: %d kg",get_pcvar_num(p_Base))
	if(pack)
		at += formatex(line[at],charsmax(line) - at,", %s +%d",pack == g_Large ? "Large Backpack" : "Small Backpack",pack == g_Large ? get_pcvar_num(p_PackLarge) : get_pcvar_num(p_PackSmall))
	if(g_WornKind[target] == 1)
		at += formatex(line[at],charsmax(line) - at,", uniform +%d",get_pcvar_num(p_Uniform))
	else if(g_WornKind[target] == 2)
		at += formatex(line[at],charsmax(line) - at,", space suit +%d",get_pcvar_num(p_Suit))
	if(g_StrengthKg[target])
		at += formatex(line[at],charsmax(line) - at,", Strength +%d",g_StrengthKg[target])
	if(g_Spice[target])
		at += formatex(line[at],charsmax(line) - at,", Spice +%d%%",get_pcvar_num(p_Spice))
	carry_line(id,chat,line)

	// the five heaviest: items by what they weigh together, and the guns no item stands for
	new top_kind[5],top_g[5],n
	for(new kind = 1;kind < MAX_KINDS && ARP_ValidItemId(kind);kind++)
	{
		new num = ARP_GetUserItemNum(target,kind)
		if(num < 1)
			continue

		new g = num * kind_grams(kind)
		if(g < 1)
			continue

		new slot = n < 5 ? n++ : -1
		if(slot < 0)
		{
			new low = 0
			for(new k = 1;k < 5;k++)
				if(top_g[k] < top_g[low])
					low = k
			if(top_g[low] >= g)
				continue
			slot = low
		}
		top_kind[slot] = kind
		top_g[slot] = g
	}

	for(new pass;pass < n;pass++)
	{
		new best = -1
		for(new k;k < n;k++)
			if(top_g[k] > 0 && (best < 0 || top_g[k] > top_g[best]))
				best = k
		if(best < 0)
			break

		new name[48],kg[16]
		ARP_GetItemName(top_kind[best],name,charsmax(name))
		kg_text(top_g[best],kg,charsmax(kg))
		formatex(line,charsmax(line),"  %d %s: %s kg",ARP_GetUserItemNum(target,top_kind[best]),name,kg)
		carry_line(id,chat,line)
		top_g[best] = 0
	}

	if(g_GunG[target] > 0)
	{
		new kg[16]
		kg_text(g_GunG[target],kg,charsmax(kg))
		formatex(line,charsmax(line),"  guns in your hands (no item): %s kg",kg)
		carry_line(id,chat,line)
	}
}

carry_line(id,bool:chat,const text[])
{
	if(chat)
		ARP_ClientPrint(id,"%s",text)
	else if(id > 0)
		console_print(id,"%s",text)
	else
		server_print("%s",text)
}
