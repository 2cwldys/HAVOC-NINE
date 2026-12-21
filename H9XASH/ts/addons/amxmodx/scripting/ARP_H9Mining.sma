#include <amxmodx>
#include <amxmisc>
#include <engine>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <tsx>
#include <tsfun>
#include <ApolloRP_Items>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Piece>
#include <h9_vgui>
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)

// H9: ARP_H9Mining -- the crystals of the asteroid, the ore, the Mining Laser that breaks them, and Spice (arp_h9_mining 1; docs\ARP_MINING.txt is the guide).
//
// THE ITEMS: six crystals, Quartz Crystal (white) to Voidstone Crystal (violet), and Spice. Ordinary Apollo RP items: they stack (inventory.ini), lie in packs, are traded,
// stored and lost at death as anything else. The Black Markets of the roleplay maps buy them (npcs.ini buy lines, which arp_h9_market moves between 70 and 140 percent and
// lowers with every one sold). msscript gives the same items through its BELONGING scripts (msscript\scripts\items\crystal_*.script, spice.script).
//
// THE ORE: seven kinds, Iron Ore to Iridium Ore and Coal, mined as a crystal is (the Mining Laser alone, the cracks, the keep, the regrow, the pay of "mine"), with a rock's sounds and
// a dull metallic light. Never contraband, never fined. The hive's Mineral Trader buys it; a Smelter (ARP_H9Craft, crafting_smelter.ini) makes metal of it.
// Coal is the commonest and cheapest, and no metal: the Smelter burns one in every smelt (its fuel; Waste Oil does it slower).
//
// ITEM NUMBERS. The crystals, Spice, Clarity Serum and Abyss Ichor are registered in the forward ARP_RegisterItems, which ARP_Core runs for every plugin in the order of
// plugins.ini; ARP_H9Carry comes after this plugin and registers the backpacks there. The ores came later, so that no item's number moves they are registered in the
// LATE STEP, late_items(), from the forward ARP_RegisterLateItems, which ARP_Core runs right after that forward has run in every plugin (the backpacks included), and
// before ARP_Init (ARP_H9Ships' ship deeds come after them). ARP_H9Craft does the same for the Smelter and its metals, and comes before this plugin in plugins.ini.
// A character's items are kept by name, so nothing a player has depends on the number; but a number typed into arp_createitems or noted down (docs\ARP_ITEMS.txt)
// should stay what it was. ARP_Init comes after the late step, so ARP_NPCs finds the ores for the salesmen of npcs.ini (the Mineral Trader buys them); ARP_H9Craft
// reads its recipes and ARP_Core its itemmodels.ini by name later or at the time of use.
//
// THE CRYSTALS THAT ARE MINED stand where configs\arp\maps\<map>\crystals.ini puts them (export-map\adv_space_asteroid\build.mjs writes it): a line
// "crystal <kind> <x> <y> <z> [yaw]", "ore <kind> <x> <y> <z> [yaw]" or "spice <x> <y> <z> [yaw]", the point of the floor it stands on. Each is an info_target with
// models\h9\crystal.mdl (its skin is the kind), models\h9\ore.mdl (its skin the ore's: 0 iron to 5 iridium, 6 coal) or models\h9\spice.mdl, solid, that only the Mining Laser
// (TS weapon 45, TSW_MININGLASER) hurts; any other gun or blow does nothing, and nothing is said: every hit of the laser adds the time since that player's last hit on it
// (at most 0.2 seconds, 0.1 for the first) to its work, and a kind's toughness (configs\arp\crystals.ini) is the seconds of steady beam it takes. Two players on one go twice
// as fast. The cracks grow in four steps (the model's bodies 0 to 3), the beam lights it in its colour, and the bar over the middle of the screen says how far it is. When the
// beam lets go the work waits arp_h9_mining_keep seconds, then goes back as fast as it was made. Broken, it is a stump (body 4) for its regrow seconds and then whole again.
// The pieces lie in one ordinary pack at its foot (ARP_DropPack, moved there; its model is itemmodels.ini's, models\h9\w_crystal.mdl or w_ore.mdl with the kind's skin),
// which E picks up.
//
// NOISE: the laser's shots are heard by msscript's monsters as all gunfire is (msscript\src\monsters\hearing.cpp: 1024 units at the shooter, 384 where it lands). msscript
// has no command to wake monsters, so the cracks and the break are only sounds, heard as far as the kind's loud says.
//
// PAY BY WORK (ARP_H9PiecePay): each player who beamed at a crystal that breaks is paid for the damage his own laser's hits did to it (3 a shot), the work
// "mine" of piecepay.ini, a unit for each point. Not for Spice. ARP_Core keeps ARP_H9PiecePay running on an adventure map such as the asteroid for this work alone.
//
// THE LAW: a kind with contraband 1 in crystals.ini (Pyrope and Voidstone as shipped) and Spice always are contraband (ARP_H9Wanted asks H9Mine_Contraband): police find
// and take them as any contraband, a stall's are seized, and a search fines each unit of them (H9Mine_Fine: the kind's fine, Spice's arp_h9_spice_fine) in place of the
// flat arp_h9_law_fine for each.
//
// SPICE is a drug (the item's handler _Spice). A dose lasts arp_h9_spice_time seconds: the health and its most are arp_h9_spice_health percent higher, the damage he takes
// arp_h9_spice_resist percent lower and the damage he deals to players arp_h9_spice_damage percent higher. A dose taken while one lasts starts the time again and adds
// nothing. When it ends the most is what it was and the health no more than that, never below 1. spice_on and spice_off are the start and the end, the screen's red rage
// haze in them (rage: the message H9Rage to a game that reads it, the userinfo key _h9rage, which builds the haze in, holds it and fades it out; The Specialists' own fade, TSFade,
// to any other); ARP_H9SpiceUntil (include\ApolloRP_H9Mining.inc) and H9Spice_Left (callfunc) say who is on it and until when.
//
// THE ADDICTION (arp_h9_spice_addiction; below, at "the addiction"): each dose adds to the character's addiction, 0 to 100, kept with the character (the table arp_h9_spice
// as thirst is kept, and the central character's data). From arp_h9_spice_addict_min a craving builds while he plays (alive, not away), and a dose stops it; past its
// threshold comes WITHDRAWAL: less most health, more hunger, a red flicker and a jolt of the screen now and then, and a growl the players near him hear. A doctor of
// ARP_NPCs, the adventure's field doctor (msscript, by the server command arp_h9_spice_cure) and the item Clarity Serum, made of Abyss Ichor at a Medical Bench, cure it.

public plugin_natives()
{
	register_library("arp_h9mining")
	register_native("ARP_H9SpiceUntil","_SpiceUntil")
	register_native("ARP_H9SpiceAddiction","_SpiceAddiction")
	set_native_filter("NativeFilter")
}

// without ARP_H9PiecePay nobody is paid for mining (h9_piece_work asks only when it runs)
public NativeFilter(const name[],index,trap)
	return (!trap && equal(name,"ARP_H9AddEarned")) ? PLUGIN_HANDLED : PLUGIN_CONTINUE

#define KINDS     14
#define SPICE     6                  // the kind that is Spice
#define ORE       7                  // the first ore: kinds ORE to KINDS - 1 are the ores, ore.mdl's skins 0 to 6
#define ROCKS     320                // crystals, ores and Spice nodes on a map at most
#define TICK      0.2
#define ROCK_MAGIC 0x4D494E45        // pev iuser4 of a crystal
#define FIRST_HIT 0.1                // the work of a player's first hit
#define MOST_HIT  0.2                // ... and the most one hit adds
#define BEAM_GONE 0.4                // seconds without a hit after which a player no longer beams at it
#define TASK_SPICE 52300
#define TASK_PULSE 52400
#define TASK_RECUT 52500

// H9Rage's ops (reTS cl_dll\h9_rage_calc.h)
#define RAGE_END   0
#define RAGE_DOSE  1
#define RAGE_FIT   2
#define RAGE_CLEAR 3
// TSFade's flags, for a game without H9Rage (the ScreenFade ones; The Specialists' client reads none of them)
#define FADE_IN      0x0000
#define FADE_OUT     0x0001
#define FADE_STAYOUT 0x0004
#define RAGE_R 160
#define RAGE_G 12
#define RAGE_B 6
#define TOLD_CRAVE 1
#define ADD_BACKOFF 60.0                  // seconds nothing is tried again after the database failed
#define ADD_SQL_TABLE_SQLITE "CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),addiction INT(11),craving INT(11),UNIQUE (authid))"
#define ADD_SQL_TABLE_MYSQL  "CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),addiction INT(11),craving INT(11),UNIQUE KEY (authid))"
#define ADD_SQL_READ         "SELECT addiction,craving FROM %s WHERE authid='%s'"
#define ADD_SQL_PUT_SQLITE   "INSERT OR REPLACE INTO %s (authid,addiction,craving) VALUES ('%s',%d,%d)"
#define ADD_SQL_PUT_MYSQL    "REPLACE INTO %s (authid,addiction,craving) VALUES ('%s',%d,%d)"

new const ROCK_CLASS[] = "arp_h9_crystal"
new const MDL_CRYSTAL[] = "models/h9/crystal.mdl"
new const MDL_SPICE[] = "models/h9/spice.mdl"
new const MDL_ORE[] = "models/h9/ore.mdl"
new const MDL_GIBS[] = "models/glassgibs.mdl"
new const MDL_ROCKGIBS[] = "models/rockgibs.mdl"
new const SND_SPICE[] = "player/heartbeat_noloop.wav"
new const SND_CURE[] = "items/smallmedkit1.wav"
// the growls of withdrawal (modelling\make-withdrawal-sounds.py)
new const SND_WITHDRAW[][] = {"h9/spice/withdraw1.wav","h9/spice/withdraw2.wav","h9/spice/withdraw3.wav"}

// the kinds: the word of the files, the item's name and its description (these names are the msscript BELONGING scripts' too; tools\check_crafting.mjs reads them here)
// Spice keeps its place (6), and the ores follow it (ORE)
new const g_KWord[KINDS][] = {"quartz","azurite","verdite","aurite","pyrope","voidstone","spice","iron","copper","tin","silver","titanium","iridium","coal"}
new const g_KName[KINDS][] = {"Quartz Crystal","Azurite Crystal","Verdite Crystal","Aurite Crystal","Pyrope Crystal","Voidstone Crystal","Spice",
	"Iron Ore","Copper Ore","Tin Ore","Silver Ore","Titanium Ore","Iridium Ore","Coal"}
// as shipped in crystals.ini: what it reads when the file or a line is not there
new const g_KDefPrice[KINDS] = {150,400,900,2000,4500,12000,20000,40,70,60,300,600,1500,20}
new const Float:g_KDefTough[KINDS] = {4.0,7.0,11.0,16.0,22.0,30.0,40.0,3.0,4.0,4.0,8.0,14.0,24.0,2.0}
new const g_KDefRegrow[KINDS] = {1200,1200,1200,1200,1200,1200,2400,900,900,900,900,900,900,600}
new const g_KDefYield[KINDS][2] = {{2,4},{2,3},{1,3},{1,2},{1,2},{1,1},{1,3},{2,4},{2,4},{2,3},{1,3},{1,2},{1,1},{3,5}}
new const g_KDefLoud[KINDS] = {1000,1100,1200,1300,1400,1600,1600,1000,1000,1000,1100,1200,1300,900}
new const g_KDefContra[KINDS] = {0,0,0,0,1,1,1,0,0,0,0,0,0,0}
new const g_KDefFine[KINDS] = {0,0,0,0,750,750,0,0,0,0,0,0,0,0}
new const g_KDefLight[KINDS][3] = {{220,235,255},{60,130,255},{60,255,110},{255,200,50},{255,50,40},{170,60,255},{255,140,30},
	{150,135,125},{180,115,80},{160,165,170},{195,200,210},{140,150,165},{165,165,190},{95,90,85}}

// a crystal and Spice crack and break as glass, the ore as rock
new const g_Crack[][] = {"debris/glass1.wav","debris/glass2.wav","debris/glass3.wav","debris/glass4.wav"}
new const g_Break[][] = {"debris/bustglass1.wav","debris/bustglass2.wav","debris/bustglass3.wav"}
new const g_OreCrack[][] = {"debris/concrete1.wav","debris/concrete2.wav","debris/concrete3.wav"}
new const g_OreBreak[][] = {"debris/bustconcrete1.wav","debris/bustconcrete2.wav"}
new bool:g_CrackOk[sizeof g_Crack]
new bool:g_BreakOk[sizeof g_Break]
new bool:g_OreCrackOk[sizeof g_OreCrack]
new bool:g_OreBreakOk[sizeof g_OreBreak]
new bool:g_SpiceSnd
new bool:g_CureSnd
new bool:g_WithdrawOk[sizeof SND_WITHDRAW]
new g_Withdraws                         // how many of them are there
new g_Gibs
new g_RockGibs

new p_On,p_Keep,p_Light
new p_SpiceFine,p_SpiceTime,p_SpiceHealth,p_SpiceResist,p_SpiceDamage,p_SpiceHaze
new p_SpiceGlow,p_SpiceRoar
new p_Addict,p_AddDose,p_AddMin,p_CraveTime,p_Afk,p_WdHealth,p_WdHunger,p_FitMin,p_FitMax,p_GrowlMin,p_GrowlMax,p_GrowlVol,p_CurePrice,p_CureGot
new p_Hunger                            // ARP_HungerMod's arp_hunger_enabled, 0 when it does not run
new g_MsgRage,g_MsgTSFade,g_MsgShake

new g_Map[64]
new bool:g_HasCrystal,bool:g_HasSpice,bool:g_HasOre   // the models are on the server and precached

// the kinds as crystals.ini has them
new g_KItem[KINDS]
new g_KPrice[KINDS]
new Float:g_KTough[KINDS]
new g_KRegrow[KINDS]
new g_KYield[KINDS][2]
new g_KLoud[KINDS]
new g_KContra[KINDS]
new g_KFine[KINDS]
new g_KLight[KINDS][3]

// the crystals of this map
new g_Rocks
new g_REnt[ROCKS]
new g_RKind[ROCKS]
new Float:g_RAt[ROCKS][3]
new Float:g_RYaw[ROCKS]
new Float:g_RWork[ROCKS]               // seconds of beam it has had
new Float:g_RLast[ROCKS]               // the last hit
new g_RStage[ROCKS]                    // the body: 0 to 3 cracks, 4 the stump
new Float:g_RBack[ROCKS]               // the stump grows back then; 0: it stands
new Float:g_RBy[ROCKS][MAX_PLAYERS + 1]   // each player's seconds of beam on it
new Float:g_RDmg[ROCKS][MAX_PLAYERS + 1]  // the damage each player's laser did to it: his pay when it breaks
new Float:g_RLit[ROCKS]                // its light was sent then
new bool:g_RAdmin[ROCKS]               // an admin put it there (arp_h9_mining_add): not in the file

// a player
new g_PRock[MAX_PLAYERS + 1]           // the crystal he beams at, plus one
new Float:g_PLast[MAX_PLAYERS + 1]     // his last hit on it
new Float:g_PBar[MAX_PLAYERS + 1]      // his bar was sent then

// Spice
new Float:g_SpiceUntil[MAX_PLAYERS + 1]
new Float:g_SpiceBase[MAX_PLAYERS + 1] // his most health before the dose
new g_FwdOn,g_FwdOff
new bool:g_KnowsRage[MAX_PLAYERS + 1]  // his game reads H9Rage (_h9rage 1)

// the addiction
new g_Addict[MAX_PLAYERS + 1]          // 0 to 100
new g_Crave[MAX_PLAYERS + 1]           // seconds of play since his last dose, while addicted
new bool:g_Withdraw[MAX_PLAYERS + 1]
new Float:g_Cut[MAX_PLAYERS + 1]       // what withdrawal took off his most health; 0.0: nothing
new g_Told[MAX_PLAYERS + 1]
new Float:g_FitAt[MAX_PLAYERS + 1]
new Float:g_GrowlAt[MAX_PLAYERS + 1]
new Float:g_HungerOwed[MAX_PLAYERS + 1] // the part of a point of hunger withdrawal has added and not yet given
new Float:g_Active[MAX_PLAYERS + 1]    // when he last moved, turned or pressed a key
new Float:g_Look[MAX_PLAYERS + 1][3]
// ... kept in the database, as ARP_HungerMod keeps thirst
new g_AddKey[MAX_PLAYERS + 1][36]
new g_AddKnown[MAX_PLAYERS + 1]        // 0: his row has not been read; 1: asked for; 2: read (or he has none), or the central character's data gave it
new g_AddSeq[MAX_PLAYERS + 1]
new bool:g_AddCentral[MAX_PLAYERS + 1] // his central character's data holds it, and the table is not written for him
new g_AddTable[64]
new g_AddMade
new Float:g_AddFailUntil

public plugin_precache()
{
	get_mapname(g_Map,charsmax(g_Map))
	h9vgui_precache()
	// registered whatever the cvars say, so that every game learns the message at connect
	g_MsgRage = engfunc(EngFunc_RegUserMsg,"H9Rage",4)

	kinds_read()
	if(!h9_cfg_num("arp_h9_mining",0))
		return

	// the models only where the map has places for them
	new bool:crystal,bool:spice,bool:ore
	places_scan(crystal,spice,ore)
	if(crystal)
	{
		g_HasCrystal = bool:file_exists(MDL_CRYSTAL,true)
		if(g_HasCrystal)
			precache_model(MDL_CRYSTAL)
		else
			log_amx("[ARP] mining: %s is missing: no crystal stands on this map",MDL_CRYSTAL)
	}
	if(spice)
	{
		g_HasSpice = bool:file_exists(MDL_SPICE,true)
		if(g_HasSpice)
			precache_model(MDL_SPICE)
		else
			log_amx("[ARP] mining: %s is missing: no spice stands on this map",MDL_SPICE)
	}
	if(ore)
	{
		g_HasOre = bool:file_exists(MDL_ORE,true)
		if(g_HasOre)
			precache_model(MDL_ORE)
		else
			log_amx("[ARP] mining: %s is missing: no ore stands on this map",MDL_ORE)
	}
	if(crystal || spice)
	{
		for(new i;i < sizeof g_Crack;i++)
			g_CrackOk[i] = mn_sound(g_Crack[i])
		for(new i;i < sizeof g_Break;i++)
			g_BreakOk[i] = mn_sound(g_Break[i])
		if(file_exists(MDL_GIBS,true))
			g_Gibs = precache_model(MDL_GIBS)
	}
	if(ore)
	{
		for(new i;i < sizeof g_OreCrack;i++)
			g_OreCrackOk[i] = mn_sound(g_OreCrack[i])
		for(new i;i < sizeof g_OreBreak;i++)
			g_OreBreakOk[i] = mn_sound(g_OreBreak[i])
		if(file_exists(MDL_ROCKGIBS,true))
			g_RockGibs = precache_model(MDL_ROCKGIBS)
	}
	g_SpiceSnd = mn_sound(SND_SPICE)
	g_CureSnd = mn_sound(SND_CURE)
	// the growls serve withdrawal (arp_h9_spice_addiction) and the rage roar of a dose (arp_h9_spice_roar)
	if(h9_cfg_num("arp_h9_spice_addiction",0) || h9_cfg_num("arp_h9_spice_roar",90) > 0)
		for(new i;i < sizeof SND_WITHDRAW;i++)
			if((g_WithdrawOk[i] = mn_sound(SND_WITHDRAW[i])))
				g_Withdraws++
			else
				log_amx("[ARP] mining: sound/%s is missing: withdrawal is not heard",SND_WITHDRAW[i])
}

bool:mn_sound(const sample[])
{
	new path[96]
	formatex(path,charsmax(path),"sound/%s",sample)
	if(!file_exists(path,true))
		return false

	precache_sound(sample)
	return true
}

public plugin_init()
{
	register_plugin("ARP - H9 Mining","1.0","HAVOC 9")
	h9vgui_init("mining")

	// 1: the crystals, Spice and the crystals that stand on a map to mine. 0: none are registered or stand (stock ARP; a change needs a map change)
	p_On = register_cvar("arp_h9_mining","0")
	// seconds the work on a crystal waits after the beam lets go, before it goes back
	p_Keep = register_cvar("arp_h9_mining_keep","15")
	// 1: a crystal under the beam lights its surroundings in its colour, and flashes when it breaks
	p_Light = register_cvar("arp_h9_mining_light","1")
	// a search's fine for each unit of Spice it finds, the whole stack counted (ARP_H9Wanted)
	p_SpiceFine = register_cvar("arp_h9_spice_fine","1000")
	// a dose of Spice: seconds it lasts, percent more health (and most health), percent less damage taken, percent more damage dealt to players
	p_SpiceTime = register_cvar("arp_h9_spice_time","120")
	p_SpiceHealth = register_cvar("arp_h9_spice_health","5")
	p_SpiceResist = register_cvar("arp_h9_spice_resist","5")
	p_SpiceDamage = register_cvar("arp_h9_spice_damage","2")
	// the alpha (0 to 160) of the red rage haze of a dose; withdrawal's flicker is half as strong again
	p_SpiceHaze = register_cvar("arp_h9_spice_haze","70")
	// 1: a player on Spice glows beige-orange (a glow shell on his model, seen by everybody), unless a cloak or another glow is on him. 0: no glow
	p_SpiceGlow = register_cvar("arp_h9_spice_glow","1")
	// how loud the rage roar is that everybody near hears when a player takes a dose, percent; 0: none (the roar is a withdrawal growl, lower)
	p_SpiceRoar = register_cvar("arp_h9_spice_roar","90")
	// 1: Spice is addictive (the addiction, below; its sounds need a map change). 0: no addiction, no withdrawal, no cure
	p_Addict = register_cvar("arp_h9_spice_addiction","0")
	// addiction (0 to 100) a dose adds; from addict_min on a craving builds
	p_AddDose = register_cvar("arp_h9_spice_addict_dose","10")
	p_AddMin = register_cvar("arp_h9_spice_addict_min","20")
	// seconds of play without a dose before withdrawal, at addiction 100; at a lower addiction as much longer (50: twice)
	p_CraveTime = register_cvar("arp_h9_spice_crave_time","1800")
	// seconds without moving, turning or a key after which a player is away, and no craving builds
	p_Afk = register_cvar("arp_h9_spice_afk","120")
	// withdrawal: percent less most health; hunger grows at this percent of its rate
	p_WdHealth = register_cvar("arp_h9_spice_withdraw_health","10")
	p_WdHunger = register_cvar("arp_h9_spice_withdraw_hunger","150")
	// withdrawal: seconds between two fits (a red flicker and a jolt of the screen), and between two growls, at random between the least and the most
	p_FitMin = register_cvar("arp_h9_spice_fit_min","45")
	p_FitMax = register_cvar("arp_h9_spice_fit_max","120")
	p_GrowlMin = register_cvar("arp_h9_spice_growl_min","30")
	p_GrowlMax = register_cvar("arp_h9_spice_growl_max","90")
	// how loud a growl is, percent
	p_GrowlVol = register_cvar("arp_h9_spice_growl_volume","80")
	// what a doctor (an NPC's or the adventure's field doctor) takes to cure the addiction
	p_CurePrice = register_cvar("arp_h9_spice_cure_price","25000")
	// the answer of arp_h9_spice_cure, for msscript: nothing to set
	p_CureGot = register_cvar("arp_h9_spice_cure_got","0",FCVAR_SPONLY)

	register_forward(FM_AddToFullPack,"SpiceGlowPost",1)
	RegisterHam(Ham_TakeDamage,"info_target","RockHurt")
	RegisterHam(Ham_TakeDamage,"player","PlayerHurt")
	RegisterHam(Ham_Killed,"player","PlayerKilled",1)
	RegisterHam(Ham_Spawn,"player","PlayerSpawn",1)

	register_concmd("arp_h9_mining_list","CmdList",ADMIN_KICK,"- the crystals of this map: kind, place, work, regrowing")
	register_concmd("arp_h9_mining_regrow","CmdRegrow",ADMIN_KICK,"- every broken crystal of this map grows back now, and all work is undone")
	register_concmd("arp_h9_mining_add","CmdAdd",ADMIN_KICK,"<kind> - puts a crystal or an ore where you look until the map changes (quartz ... voidstone, spice, iron ... iridium, coal)")
	register_srvcmd("arp_h9_mining_reload","CmdReload",_,"- reads configs\arp\crystals.ini again (the kinds; the places need a map change)")
	register_concmd("arp_h9_spice_addict","CmdAddict",ADMIN_KICK,"<player> [addiction] [craving seconds] - says or sets a player's addiction to Spice")
	register_srvcmd("arp_h9_spice_cure","CmdCure",_,"<entindex> [ask] - msscript's field doctor: cures a player's addiction to Spice for arp_h9_spice_cure_price (ask: his addiction); the answer is arp_h9_spice_cure_got")

	g_MsgTSFade = get_user_msgid("TSFade")
	g_MsgShake = get_user_msgid("ScreenShake")

	g_FwdOn = CreateMultiForward("ARP_H9_SpiceOn",ET_IGNORE,FP_CELL,FP_CELL)
	g_FwdOff = CreateMultiForward("ARP_H9_SpiceOff",ET_IGNORE,FP_CELL,FP_CELL)

	set_task(TICK,"Tick",_,_,_,"b")
	set_task(1.0,"AddictTick",_,_,_,"b")
}

public ARP_Init()
{
	ARP_RegisterPlugin("H9 Mining","1.0","HAVOC 9","Crystals, the Mining Laser and Spice")
	ARP_RegisterEvent("HUD_Render","EventHudRender")
	ARP_RegisterEvent("Player_Ready","EventPlayerReady")
	ARP_RegisterEvent("Player_Save","EventPlayerSave")
}

public ARP_Error(const Reason[])
	pause("d")

public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_mining",0))
		return

	// literal names: tools\check_crafting.mjs and the msscript scripts know them so
	g_KItem[0] = ARP_RegisterItem("Quartz Crystal","_Crystal","A clear white crystal from the asteroid. Black Markets buy it.",0)
	g_KItem[1] = ARP_RegisterItem("Azurite Crystal","_Crystal","A blue crystal from the asteroid. Black Markets buy it.",0)
	g_KItem[2] = ARP_RegisterItem("Verdite Crystal","_Crystal","A green crystal from the asteroid's mine. Black Markets buy it.",0)
	g_KItem[3] = ARP_RegisterItem("Aurite Crystal","_Crystal","A golden crystal from deep in the asteroid. Black Markets buy it.",0)
	g_KItem[4] = ARP_RegisterItem("Pyrope Crystal","_Crystal","A red crystal from the asteroid's heart. Black Markets buy it.",0)
	g_KItem[5] = ARP_RegisterItem("Voidstone Crystal","_Crystal","The rarest crystal, violet and cold. Black Markets buy it.",0)
	g_KItem[SPICE] = ARP_RegisterItem("Spice","_Spice","An illegal drug from the asteroid's depths. Use it to take a dose.",1)
	// the cure of the addiction, made at a Medical Bench, and its rare part, which the asteroid's great beasts carry (msscript's abyss_ichor)
	ARP_RegisterItem("Clarity Serum","_Clarity","A rare serum that cures an addiction to Spice and its withdrawal. Made at a Medical Bench.",1)
	ARP_RegisterItem("Abyss Ichor","_Ichor","Black ichor from the veins of the asteroid's great beasts, very rare. A Medical Bench makes Clarity Serum of it.",0)
}

// THE LATE STEP (ARP_Core's forward ARP_RegisterLateItems, from its precache): the ores, after every item of ARP_RegisterItems (the backpacks of ARP_H9Carry too), so
// that no item's number moves. See ITEM NUMBERS at the top
public ARP_RegisterLateItems()
	late_items()

late_items()
{
	if(!h9_cfg_num("arp_h9_mining",0))
		return

	// literal names, as the crystals' (tools\check_crafting.mjs, tools\gen_items.py)
	g_KItem[ORE] = ARP_RegisterItem("Iron Ore","_Ore","Raw iron ore. A Smelter makes Steel Plate of it.",0)
	g_KItem[ORE + 1] = ARP_RegisterItem("Copper Ore","_Ore","Raw copper ore. A Smelter makes Copper Wire of it.",0)
	g_KItem[ORE + 2] = ARP_RegisterItem("Tin Ore","_Ore","Raw tin ore. A Smelter makes Solder of it.",0)
	g_KItem[ORE + 3] = ARP_RegisterItem("Silver Ore","_Ore","Raw silver ore. A Smelter makes Silver Contacts of it.",0)
	g_KItem[ORE + 4] = ARP_RegisterItem("Titanium Ore","_Ore","Raw titanium ore. A Smelter makes Titanium Plate of it.",0)
	g_KItem[ORE + 5] = ARP_RegisterItem("Iridium Ore","_Ore","Rare iridium ore. A Smelter makes Iridium Ingot of it.",0)
	g_KItem[ORE + 6] = ARP_RegisterItem("Coal","_Coal","The Smelter's fuel: each smelt burns one.",0)
}

public plugin_cfg()
{
	places_read()
	p_Hunger = get_cvar_pointer("arp_hunger_enabled")
}

public client_putinserver(id)
{
	g_KnowsRage[id] = knows_rage(id)
	g_Addict[id] = g_Crave[id] = g_Told[id] = 0
	g_Withdraw[id] = false
	g_Cut[id] = g_HungerOwed[id] = 0.0
	g_Active[id] = get_gametime()
	g_AddKey[id][0] = 0
	g_AddKnown[id] = 0
	g_AddCentral[id] = false
	g_AddSeq[id]++
}

public client_infochanged(id)
	if(is_user_connected(id))
		g_KnowsRage[id] = knows_rage(id)

bool:knows_rage(id)
{
	if(is_user_bot(id))
		return false
	new v[4]
	h9_uinfo_get(id,"_h9rage",v,charsmax(v))
	return str_to_num(v) >= 1
}

public client_disconnected(id)
{
	g_PRock[id] = 0
	// his work on the crystals goes with him: who comes in his place starts from nothing
	for(new r;r < g_Rocks;r++)
	{
		g_RBy[r][id] = 0.0
		g_RDmg[r][id] = 0.0
	}
	if(g_SpiceUntil[id] > 0.0)
		spice_end(id,true)
	remove_task(id + TASK_RECUT)
}

// a menu chosen, a chat line or the inventory window: he is at his keys
public client_command(id)
{
	new cmd[12]
	read_argv(0,cmd,charsmax(cmd))
	if(equal(cmd,"menuselect") || equal(cmd,"say") || equal(cmd,"say_team") || equal(cmd,"h9inv"))
		g_Active[id] = get_gametime()
	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- crystals.ini: the kinds

kinds_read()
{
	for(new k;k < KINDS;k++)
	{
		g_KPrice[k] = g_KDefPrice[k]
		g_KTough[k] = g_KDefTough[k]
		g_KRegrow[k] = g_KDefRegrow[k]
		g_KYield[k] = g_KDefYield[k]
		g_KLoud[k] = g_KDefLoud[k]
		g_KContra[k] = g_KDefContra[k]
		g_KFine[k] = g_KDefFine[k]
		g_KLight[k] = g_KDefLight[k]
	}

	new path[128]
	get_configsdir(path,charsmax(path))
	add(path,charsmax(path),"/arp/crystals.ini")
	new fp = fopen(path,"rt")
	if(!fp)
	{
		log_amx("[ARP] mining: %s is not there: the kinds are as shipped",path)
		return
	}

	new line[160],key[24],value[96],k = -1,a[12],b[12],c[12]
	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '/')
			continue

		if(line[0] == '[')
		{
			replace(line,charsmax(line),"[","")
			replace(line,charsmax(line),"]","")
			trim(line)
			k = kind_word(line)
			if(k < 0)
				log_amx("[ARP] mining: crystals.ini has a kind [%s] that there is not",line)
			continue
		}
		if(k < 0)
			continue

		strtok(line,key,charsmax(key),value,charsmax(value),'=')
		trim(key)
		trim(value)
		if(equali(key,"price"))
			g_KPrice[k] = max(str_to_num(value),0)
		else if(equali(key,"toughness"))
			g_KTough[k] = floatclamp(str_to_float(value),0.5,600.0)
		else if(equali(key,"regrow"))
			g_KRegrow[k] = clamp(str_to_num(value),10,86400)
		else if(equali(key,"yield"))
		{
			a[0] = 0
			b[0] = 0
			parse(value,a,charsmax(a),b,charsmax(b))
			g_KYield[k][0] = clamp(str_to_num(a),1,50)
			g_KYield[k][1] = clamp(b[0] ? str_to_num(b) : g_KYield[k][0],g_KYield[k][0],50)
		}
		else if(equali(key,"loud"))
			g_KLoud[k] = clamp(str_to_num(value),100,6000)
		else if(equali(key,"contraband"))
			g_KContra[k] = str_to_num(value) ? 1 : 0
		else if(equali(key,"fine"))
			g_KFine[k] = max(str_to_num(value),0)
		else if(equali(key,"light"))
		{
			a[0] = 0
			b[0] = 0
			c[0] = 0
			parse(value,a,charsmax(a),b,charsmax(b),c,charsmax(c))
			g_KLight[k][0] = clamp(str_to_num(a),0,255)
			g_KLight[k][1] = clamp(str_to_num(b),0,255)
			g_KLight[k][2] = clamp(str_to_num(c),0,255)
		}
		else
			log_amx("[ARP] mining: crystals.ini [%s] has a line it does not know: %s",g_KWord[k],line)
	}
	fclose(fp)

	// Spice is always contraband, and its fine is arp_h9_spice_fine's; ore never is, and is never fined
	g_KContra[SPICE] = 1
	for(new k = ORE;k < KINDS;k++)
	{
		g_KContra[k] = 0
		g_KFine[k] = 0
	}
}

// the model of a kind, whether it was loaded, and its skin
mdl_of(k,mdl[],len)
	copy(mdl,len,k == SPICE ? MDL_SPICE : k >= ORE ? MDL_ORE : MDL_CRYSTAL)

bool:has_model(k)
	return k == SPICE ? g_HasSpice : k >= ORE ? g_HasOre : g_HasCrystal

skin_of(k)
	return k == SPICE ? 0 : k >= ORE ? k - ORE : k

kind_word(const word[])
{
	for(new k;k < KINDS;k++)
		if(equali(word,g_KWord[k]))
			return k

	return -1
}

kind_of_item(item)
{
	if(item < 1)
		return -1
	for(new k;k < KINDS;k++)
		if(g_KItem[k] == item)
			return k

	return -1
}

// ---------------------------------------------------------------------------------------------------------------------- the map's places

places_path(path[],len)
{
	get_configsdir(path,len)
	format(path,len,"%s/arp/maps/%s/crystals.ini",path,g_Map)
}

// whether the map's file has crystals, spice and ore, for the precache
places_scan(&bool:crystal,&bool:spice,&bool:ore)
{
	new path[160],line[160],word[16]
	places_path(path,charsmax(path))
	new fp = fopen(path,"rt")
	if(!fp)
		return

	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		word[0] = 0
		parse(line,word,charsmax(word))
		if(equali(word,"crystal"))
			crystal = true
		else if(equali(word,"spice"))
			spice = true
		else if(equali(word,"ore"))
			ore = true
	}
	fclose(fp)
}

places_read()
{
	if(!h9_cfg_num("arp_h9_mining",0) || (!g_HasCrystal && !g_HasSpice && !g_HasOre))
		return

	new path[160],line[192],word[16],kind[16],xs[16],ys[16],zs[16],yaw[16],n
	places_path(path,charsmax(path))
	new fp = fopen(path,"rt")
	if(!fp)
		return

	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		n++
		if(!line[0] || line[0] == ';' || line[0] == '/')
			continue

		word[0] = 0
		kind[0] = 0
		xs[0] = 0
		ys[0] = 0
		zs[0] = 0
		yaw[0] = 0
		new k = -1
		parse(line,word,charsmax(word))
		if(equali(word,"spice"))
		{
			parse(line,word,charsmax(word),xs,charsmax(xs),ys,charsmax(ys),zs,charsmax(zs),yaw,charsmax(yaw))
			k = SPICE
		}
		else if(equali(word,"crystal") || equali(word,"ore"))
		{
			parse(line,word,charsmax(word),kind,charsmax(kind),xs,charsmax(xs),ys,charsmax(ys),zs,charsmax(zs),yaw,charsmax(yaw))
			k = kind_word(kind)
			// "crystal" names a crystal, "ore" an ore
			if(k == SPICE || (k >= ORE) != bool:equali(word,"ore"))
				k = -1
		}
		if(k < 0 || !zs[0])
		{
			log_amx("[ARP] mining: %s, line %d: not a crystal, ore or spice and its place: %s",path,n,line)
			continue
		}

		new Float:at[3]
		at[0] = str_to_float(xs)
		at[1] = str_to_float(ys)
		at[2] = str_to_float(zs)
		if(rock_add(k,at,yaw[0] ? str_to_float(yaw) : random_float(0.0,360.0)) == -1)
			break
	}
	fclose(fp)

	if(g_Rocks)
		log_amx("[ARP] mining: %d crystals, ores and Spice nodes stand on %s",g_Rocks,g_Map)
}

// one more crystal: its index, -1 when none can stand
rock_add(k,const Float:at[3],Float:yaw)
{
	if(g_Rocks >= ROCKS)
	{
		log_amx("[ARP] mining: more than %d crystals, ores and Spice nodes on %s: the rest are left out",ROCKS,g_Map)
		return -1
	}
	if(!has_model(k))
		return -2

	new ent = create_entity("info_target")
	if(!ent)
		return -1

	new r = g_Rocks++
	g_REnt[r] = ent
	g_RKind[r] = k
	g_RYaw[r] = yaw
	g_RAdmin[r] = false

	// the floor under the point the file gives, if it is a little off
	new Float:from[3],Float:to[3],Float:end[3]
	from = at
	to = at
	from[2] += 16.0
	to[2] -= 64.0
	engfunc(EngFunc_TraceLine,from,to,IGNORE_MONSTERS,0,0)
	new Float:frac
	get_tr2(0,TR_flFraction,frac)
	g_RAt[r] = at
	if(frac < 1.0 && !get_tr2(0,TR_StartSolid))
	{
		get_tr2(0,TR_vecEndPos,end)
		g_RAt[r][2] = end[2]
	}

	new mdl[32]
	mdl_of(k,mdl,charsmax(mdl))
	set_pev(ent,pev_classname,ROCK_CLASS)
	engfunc(EngFunc_SetModel,ent,mdl)
	set_pev(ent,pev_skin,skin_of(k))
	new Float:ang[3]
	ang[1] = yaw
	set_pev(ent,pev_angles,ang)
	set_pev(ent,pev_movetype,MOVETYPE_NONE)
	set_pev(ent,pev_solid,SOLID_BBOX)
	set_pev(ent,pev_takedamage,DAMAGE_YES)
	set_pev(ent,pev_health,1000000.0)
	set_pev(ent,pev_iuser3,r)
	set_pev(ent,pev_iuser4,ROCK_MAGIC)
	engfunc(EngFunc_SetOrigin,ent,g_RAt[r])
	rock_whole(r)

	return r
}

rock_of(ent)
{
	if(ent <= MAX_PLAYERS || !pev_valid(ent) || pev(ent,pev_iuser4) != ROCK_MAGIC)
		return -1

	new r = pev(ent,pev_iuser3)
	return r >= 0 && r < g_Rocks && g_REnt[r] == ent ? r : -1
}

// whole: its full box and no cracks
rock_whole(r)
{
	g_RWork[r] = 0.0
	g_RStage[r] = 0
	g_RBack[r] = 0.0
	for(new id;id <= MAX_PLAYERS;id++)
	{
		g_RBy[r][id] = 0.0
		g_RDmg[r][id] = 0.0
	}
	rock_size(r)
	rock_look(r)
}

rock_size(r)
{
	// crystal.mdl: about 42 across and 56 high, its stump 19; ore.mdl 44 across and 49 high; spice.mdl lower. The box is a little inside them, so nobody sticks on an edge
	new k = g_RKind[r],Float:high = k == SPICE ? 30.0 : k >= ORE ? 44.0 : 50.0
	if(g_RStage[r] >= 4)
		high = k == SPICE ? 10.0 : k >= ORE ? 15.0 : 17.0
	new Float:lo[3] = {-17.0,-17.0,0.0},Float:hi[3]
	hi[0] = 17.0
	hi[1] = 17.0
	hi[2] = high
	engfunc(EngFunc_SetSize,g_REnt[r],lo,hi)
}

// its body by the work done, and the glow of the beam
rock_look(r)
{
	new ent = g_REnt[r],k = g_RKind[r]
	set_pev(ent,pev_body,g_RStage[r])
	if(g_RStage[r] < 4 && g_RWork[r] > 0.0)
	{
		new Float:f = floatmin(g_RWork[r] / g_KTough[k],1.0),Float:c[3]
		for(new i;i < 3;i++)
			c[i] = float(g_KLight[k][i])
		set_pev(ent,pev_renderfx,kRenderFxGlowShell)
		set_pev(ent,pev_rendercolor,c)
		set_pev(ent,pev_rendermode,kRenderNormal)
		set_pev(ent,pev_renderamt,3.0 + 9.0 * f)
	}
	else
	{
		set_pev(ent,pev_renderfx,kRenderFxNone)
		set_pev(ent,pev_renderamt,255.0)
	}
}

stage_for(r)
{
	new Float:f = g_RWork[r] / g_KTough[g_RKind[r]]
	return f < 0.25 ? 0 : f < 0.5 ? 1 : f < 0.75 ? 2 : 3
}

// ---------------------------------------------------------------------------------------------------------------------- the beam

public RockHurt(ent,inflictor,attacker,Float:damage,bits)
{
	new r = rock_of(ent)
	if(r < 0)
		return HAM_IGNORED
	if(!get_pcvar_num(p_On) || g_RStage[r] >= 4 || attacker < 1 || attacker > MAX_PLAYERS || !is_user_alive(attacker))
		return HAM_SUPERCEDE

	// any other gun or blow does nothing, and nothing is said (a fight with monsters beside a node would fill the chat)
	new Float:now = get_gametime(),dummy
	if(ts_getuserwpn(attacker,dummy,dummy,dummy,dummy) != TSW_MININGLASER)
		return HAM_SUPERCEDE

	// every hit's damage is paid, also one in the same moment as the last that adds no work
	if(damage > 0.0 && g_RKind[r] != SPICE)
		g_RDmg[r][attacker] += floatmin(damage,1000.0)

	new Float:dt = FIRST_HIT
	if(g_PRock[attacker] == r + 1 && now - g_PLast[attacker] < BEAM_GONE)
		dt = floatmin(now - g_PLast[attacker],MOST_HIT)
	g_PRock[attacker] = r + 1
	g_PLast[attacker] = now
	if(dt <= 0.0)
		return HAM_SUPERCEDE

	new k = g_RKind[r]
	g_RWork[r] += dt
	g_RBy[r][attacker] += dt
	g_RLast[r] = now

	if(g_RWork[r] >= g_KTough[k])
	{
		rock_break(r,attacker)
		return HAM_SUPERCEDE
	}

	new stage = stage_for(r)
	if(stage != g_RStage[r])
	{
		if(stage > g_RStage[r])
		{
			if(g_RKind[r] >= ORE)
				rock_sound(r,g_OreCrack,g_OreCrackOk,sizeof g_OreCrack,0.75)
			else
				rock_sound(r,g_Crack,g_CrackOk,sizeof g_Crack,0.75)
		}
		g_RStage[r] = stage
	}
	rock_look(r)
	rock_light(r,now,false)
	bar(attacker,r,now,false)

	return HAM_SUPERCEDE
}

// one of the sounds, as loud as the kind is
rock_sound(r,const list[][],const bool:ok[],num,Float:vol)
{
	new pick[8],n
	for(new i;i < num && n < sizeof pick;i++)
		if(ok[i])
			pick[n++] = i
	if(!n)
		return

	new Float:attn = floatclamp(1000.0 / float(g_KLoud[g_RKind[r]]),0.1,4.0)
	emit_sound(g_REnt[r],CHAN_BODY,list[pick[random(n)]],vol,attn,0,random_num(92,108))
}

// the light of the beam (arp_h9_mining_light), brighter as the work goes on; a flash when it breaks
rock_light(r,Float:now,bool:flash)
{
	if(!get_pcvar_num(p_Light) || (!flash && now - g_RLit[r] < 0.3))
		return

	g_RLit[r] = now
	new k = g_RKind[r],Float:f = floatmin(g_RWork[r] / g_KTough[k],1.0)
	new at[3]
	at[0] = floatround(g_RAt[r][0])
	at[1] = floatround(g_RAt[r][1])
	at[2] = floatround(g_RAt[r][2] + 32.0)

	message_begin(MSG_PVS,SVC_TEMPENTITY,at)
	write_byte(TE_DLIGHT)
	write_coord(at[0])
	write_coord(at[1])
	write_coord(at[2])
	write_byte(flash ? 30 : 10 + floatround(10.0 * f))
	write_byte(g_KLight[k][0])
	write_byte(g_KLight[k][1])
	write_byte(g_KLight[k][2])
	write_byte(flash ? 8 : 4)
	write_byte(flash ? 40 : 10)
	message_end()
}

// his bar: the kind and how far the work is
bar(id,r,Float:now,bool:last)
{
	if(!last && now - g_PBar[id] < 0.2)
		return

	g_PBar[id] = now
	new k = g_RKind[r],text[96],permille = floatround(1000.0 * floatmin(g_RWork[r] / g_KTough[k],1.0))
	if(last)
		formatex(text,charsmax(text),"%s^nThe cracks hold for %d seconds",g_KName[k],max(get_pcvar_num(p_Keep),0))
	else
		formatex(text,charsmax(text),"%s^n%s",g_KName[k],permille < 250 ? "Cutting" : permille < 500 ? "It cracks" : permille < 750 ? "It splits" : "Nearly through")
	h9vgui_notice_bar(id,"mining.bar",text,permille,last ? 2.5 : 0.8,g_KLight[k][0] / 2 + 100,g_KLight[k][1] / 2 + 100,g_KLight[k][2] / 2 + 100,-1.0,0.62)
}

// it breaks: the pieces in a pack at its foot, the pay, the stump
rock_break(r,by)
{
	new k = g_RKind[r],Float:now = get_gametime()
	if(k >= ORE)
		rock_sound(r,g_OreBreak,g_OreBreakOk,sizeof g_OreBreak,1.0)
	else
		rock_sound(r,g_Break,g_BreakOk,sizeof g_Break,1.0)
	rock_light(r,now,true)
	gibs(r)

	new n = random_num(g_KYield[k][0],g_KYield[k][1])
	new most = by,bool:pay = k != SPICE && paid()
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && g_RBy[r][id] > g_RBy[r][most])
			most = id
	pieces(r,most,n)

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(g_PRock[id] == r + 1)
			g_PRock[id] = 0
		if(g_RBy[r][id] <= 0.0 || !is_user_connected(id))
			continue

		new earned = pay && g_RDmg[r][id] >= 1.0 ? h9_piece_work(id,floatround(g_RDmg[r][id]),"mine") : 0
		if(earned > 0)
			ARP_ClientPrint(id,"Your laser did %d damage to it: you earned $%d for your work.",floatround(g_RDmg[r][id]),earned)
		h9vgui_notice_bar(id,"mining.bar",k == SPICE ? "Spice^nThe crust breaks open" : k >= ORE ? "The ore breaks^nPick up the pieces (E)" : "The crystal breaks^nPick up the pieces (E)",1000,2.5,150,220,150,-1.0,0.62)
	}
	ARP_ClientPrint(most,"%s breaks: %d piece%s lie%s at its foot. E picks %s up.",g_KName[k],n,n == 1 ? "" : "s",n == 1 ? "s" : "",n == 1 ? "it" : "them")

	g_RWork[r] = 0.0
	g_RStage[r] = 4
	g_RBack[r] = now + float(g_KRegrow[k])
	for(new id;id <= MAX_PLAYERS;id++)
	{
		g_RBy[r][id] = 0.0
		g_RDmg[r][id] = 0.0
	}
	rock_size(r)
	rock_look(r)
}

// whether ARP_H9PiecePay runs (a native of a paused plugin is an error): ARP_Core keeps it on an adventure map, where it pays the mining alone
bool:paid()
{
	new plugin = is_plugin_loaded("ARP_H9PiecePay.amxx",true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))
	return equal(status,"running") || equal(status,"debug")
}

// the pack of n pieces at its foot, on the side of the one who broke it
pieces(r,id,n)
{
	new k = g_RKind[r]
	if(!g_KItem[k] || !is_user_connected(id))
		return

	new pack = ARP_DropPack(id,g_KItem[k],n)
	if(pack < 1 || !pev_valid(pack))
		return

	new Float:me[3],Float:at[3],Float:d[3],Float:len
	pev(id,pev_origin,me)
	for(new i;i < 2;i++)
		d[i] = me[i] - g_RAt[r][i]
	len = floatsqroot(d[0] * d[0] + d[1] * d[1])
	if(len < 1.0)
	{
		d[0] = 1.0
		len = 1.0
	}
	at[0] = g_RAt[r][0] + d[0] / len * 30.0
	at[1] = g_RAt[r][1] + d[1] / len * 30.0
	at[2] = g_RAt[r][2] + 24.0

	new Float:was[3]
	pev(pack,pev_origin,was)
	entity_set_origin(pack,at)
	drop_to_floor(pack)
	set_pev(pack,pev_skin,skin_of(k))

	// the picture over the pack goes with it (ARP_Core's iuser3)
	new icon = pev(pack,pev_iuser3),Float:now[3]
	if(icon > MAX_PLAYERS && pev_valid(icon))
	{
		new Float:ip[3]
		pev(pack,pev_origin,now)
		pev(icon,pev_origin,ip)
		for(new i;i < 3;i++)
			ip[i] += now[i] - was[i]
		entity_set_origin(icon,ip)
	}
}

gibs(r)
{
	new bool:ore = g_RKind[r] >= ORE,model = ore ? g_RockGibs : g_Gibs
	if(!model)
		return

	new at[3]
	at[0] = floatround(g_RAt[r][0])
	at[1] = floatround(g_RAt[r][1])
	at[2] = floatround(g_RAt[r][2] + 28.0)
	message_begin(MSG_PVS,SVC_TEMPENTITY,at)
	write_byte(TE_BREAKMODEL)
	write_coord(at[0])
	write_coord(at[1])
	write_coord(at[2])
	write_coord(36)
	write_coord(36)
	write_coord(40)
	write_coord(0)
	write_coord(0)
	write_coord(60)
	write_byte(20)
	write_short(model)
	write_byte(14)
	write_byte(30)
	write_byte(ore ? 0x40 : 0x01)        // BREAK_CONCRETE, BREAK_GLASS
	message_end()
}

// every TICK: the work that waits and goes back, the stumps that grow back, the bars of those who stopped
public Tick()
{
	if(!g_Rocks)
		return

	new Float:now = get_gametime(),Float:keep = floatmax(get_pcvar_float(p_Keep),0.0)
	for(new r;r < g_Rocks;r++)
	{
		if(g_RStage[r] >= 4)
		{
			if(g_RBack[r] > 0.0 && now >= g_RBack[r])
				rock_whole(r)
			continue
		}
		if(g_RWork[r] <= 0.0 || now - g_RLast[r] < keep)
			continue

		g_RWork[r] = floatmax(g_RWork[r] - TICK,0.0)
		if(g_RWork[r] <= 0.0)
			for(new id;id <= MAX_PLAYERS;id++)
			{
				g_RBy[r][id] = 0.0
				g_RDmg[r][id] = 0.0
			}
		g_RStage[r] = stage_for(r)
		rock_look(r)
	}

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		new r = g_PRock[id] - 1
		if(r < 0 || now - g_PLast[id] < BEAM_GONE)
			continue

		g_PRock[id] = 0
		if(is_user_connected(id) && g_RStage[r] < 4 && g_RWork[r] > 0.0)
			bar(id,r,now,true)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the items

public _Crystal(id,item)
{
	new k = kind_of_item(item)
	if(k < 0)
		return

	ARP_ClientPrint(id,"%s: the Black Markets of the towns buy it, about $%d each as the market stands.%s",g_KName[k],g_KPrice[k],g_KContra[k] ? " It is smuggled: the police take it and fine you for each." : "")
}

public _Ore(id,item)
{
	new k = kind_of_item(item)
	if(k < ORE)
		return

	ARP_ClientPrint(id,"%s: a Smelter makes metal of it. The Mineral Trader of the hive's spaceport buys it, about $%d each.",g_KName[k],g_KPrice[k])
}

public _Coal(id,item)
{
	new k = kind_of_item(item)
	if(k < ORE)
		return

	ARP_ClientPrint(id,"%s: a Smelter burns one in every smelt. The Mineral Trader of the hive's spaceport buys it, about $%d each.",g_KName[k],g_KPrice[k])
}

// ARP_H9Wanted (callfunc): whether an item is one of the contraband kinds
public H9Mine_Contraband(item)
{
	new k = kind_of_item(item)
	return k >= 0 && g_KContra[k] ? 1 : 0
}

// ARP_H9Wanted (callfunc): a search's fine for each unit of the item; 0: none of its own
public H9Mine_Fine(item)
{
	new k = kind_of_item(item)
	if(k < 0 || !g_KContra[k])
		return 0

	return k == SPICE ? max(get_pcvar_num(p_SpiceFine),0) : g_KFine[k]
}

// ---------------------------------------------------------------------------------------------------------------------- Spice

public _Spice(id,item)
{
	if(!is_user_alive(id))
		return

	// first the addiction, which ends a withdrawal and gives back the most health it took, so that the dose counts from that
	addict_dose(id)
	spice_on(id)
}

// a dose starts, or starts again: the screen's red rage haze, his health, the time
spice_on(id)
{
	new Float:now = get_gametime(),bool:renewed = g_SpiceUntil[id] > now
	g_SpiceUntil[id] = now + float(clamp(get_pcvar_num(p_SpiceTime),5,3600))

	if(!renewed)
	{
		new Float:most,Float:hp,Float:more
		pev(id,pev_max_health,most)
		if(most <= 0.0)
			most = 100.0
		g_SpiceBase[id] = most
		more = most * float(clamp(get_pcvar_num(p_SpiceHealth),0,100)) / 100.0
		pev(id,pev_health,hp)
		set_pev(id,pev_max_health,most + more)
		set_pev(id,pev_health,hp + more)
	}

	if(g_SpiceSnd)
		emit_sound(id,CHAN_ITEM,SND_SPICE,0.6,ATTN_STATIC,0,PITCH_NORM)
	// the rage roar, for everybody near: a growl of withdrawal, deeper
	new roar = clamp(get_pcvar_num(p_SpiceRoar),0,100)
	if(roar > 0 && g_Withdraws > 0)
	{
		new list[sizeof SND_WITHDRAW],n
		for(new i;i < sizeof SND_WITHDRAW;i++)
			if(g_WithdrawOk[i])
				list[n++] = i
		if(n)
			emit_sound(id,CHAN_VOICE,SND_WITHDRAW[list[random(n)]],float(roar) / 100.0,ATTN_NORM,0,random_num(82,92))
	}
	// the haze builds in (or holds longer, when he was on it); a game without H9Rage gets a TSFade that holds, sent again every 10 seconds (TSFade lasts 16 at most)
	rage(id,RAGE_DOSE,haze_alpha(),floatround((g_SpiceUntil[id] - now) * 10.0),renewed ? 0.0 : 3.5)
	remove_task(id + TASK_PULSE)
	set_task(10.0,"SpicePulse",id + TASK_PULSE,_,_,"b")
	remove_task(id + TASK_SPICE)
	set_task(g_SpiceUntil[id] - now,"SpiceEnd",id + TASK_SPICE)

	ARP_ClientPrint(id,renewed ? "The Spice burns again: its time starts anew." : "Spice: you feel sharp and hard to hurt.")

	new ret
	ExecuteForward(g_FwdOn,ret,id,renewed ? 1 : 0)
}

// A player on Spice glows beige-orange for everybody, as long as nothing else has a look on him (a cloak, a shield, another plugin's glow)
public SpiceGlowPost(es,e,ent,host,hostflags,player,pSet)
{
	if(!player || ent < 1 || ent > MAX_PLAYERS || g_SpiceUntil[ent] <= 0.0 || !get_orig_retval() || !get_pcvar_num(p_SpiceGlow))
		return FMRES_IGNORED
	if(get_es(es,ES_RenderMode) != kRenderNormal || get_es(es,ES_RenderFx) != kRenderFxNone)
		return FMRES_IGNORED
	set_es(es,ES_RenderFx,kRenderFxGlowShell)
	set_es(es,ES_RenderColor,{225,165,105})
	set_es(es,ES_RenderAmt,12)
	return FMRES_IGNORED
}

public SpicePulse(task)
{
	new id = task - TASK_PULSE
	if(is_user_alive(id) && g_SpiceUntil[id] > 0.0 && !knows_rage(id))
		rage(id,RAGE_DOSE,haze_alpha(),0,0.0)
}

public SpiceEnd(task)
{
	new id = task - TASK_SPICE
	if(g_SpiceUntil[id] > 0.0)
		spice_off(id)
}

// the dose ends: his most health is what it was, his health no more than that and at least 1
spice_off(id)
{
	if(is_user_alive(id))
	{
		new Float:hp
		pev(id,pev_health,hp)
		set_pev(id,pev_max_health,g_SpiceBase[id])
		if(hp > g_SpiceBase[id])
			set_pev(id,pev_health,floatmax(g_SpiceBase[id],1.0))
		rage(id,RAGE_END,haze_alpha(),40,4.0)
		ARP_ClientPrint(id,"The Spice wears off.")
	}
	spice_end(id,false)
}

// what is kept of the dose goes; dead: he died or left, and his health is not touched
spice_end(id,bool:dead)
{
	remove_task(id + TASK_SPICE)
	remove_task(id + TASK_PULSE)
	g_SpiceUntil[id] = 0.0

	new ret
	ExecuteForward(g_FwdOff,ret,id,dead ? 1 : 0)
}

haze_alpha()
	return clamp(get_pcvar_num(p_SpiceHaze),0,160)

// The red rage over his screen. A game that reads H9Rage (reTS cl_dll\h9_rage.cpp) is sent the op, the alpha and the tenths of a second (DOSE: the dose's time left,
// END: the fade, FIT: the flicker), and builds the haze in, holds it with a throb and fades it out by itself. Whether it reads it is his userinfo's _h9rage NOW,
// not as it was when he came in: a key that reached the server after client_putinserver (the H9 engine sends the keys that do not fit the connect packet just
// after it) or a change the forward did not see would leave the haze on the fallback below for the whole map.
// Any other game gets The Specialists' own fade, TSFade: its client.dll writes the engine's screen fade every frame from TSFade and the slow-motion tint
// (reTS cl_dll\view.cpp, as the original client does), so a ScreenFade sent by a plugin never shows in TS. TSFade rises over the first half of what is not
// held, holds, then falls, at most 16 seconds: DOSE rises over `seconds` (a quarter second for a renewal or SpicePulse's resend every 10 seconds) and holds
// past the next resend; FIT is a flash of `seconds`; END and CLEAR take it away.
rage(id,op,alpha,tenths,Float:seconds)
{
	if(!is_user_connected(id) || is_user_bot(id))
		return

	g_KnowsRage[id] = knows_rage(id)
	if(g_KnowsRage[id] && g_MsgRage)
	{
		// fakemeta's MessageBegin: AMX Mod X's message_begin refuses a message a plugin registered (docs\PITFALLS.txt, 2)
		engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgRage,Float:{0.0,0.0,0.0},id)
		write_byte(op)
		write_byte(clamp(alpha,0,255))
		write_short(clamp(tenths,0,32767))
		message_end()
		return
	}
	if(!g_MsgTSFade)
		return

	new Float:length,Float:hold
	if(op == RAGE_DOSE)
	{
		// 15.9 s, the most a short of 1/4096 s holds: SpicePulse sends it again every 10
		new Float:rise = floatclamp(seconds,0.25,5.0)
		length = 15.9
		hold = length - 2.0 * rise
	}
	else if(op == RAGE_FIT)
		length = floatclamp(seconds,0.2,3.0)
	else
		alpha = 0 // END, CLEAR: a fade of nothing takes the last one's place
	message_begin(op == RAGE_FIT ? MSG_ONE_UNRELIABLE : MSG_ONE,g_MsgTSFade,_,id)
	write_short(clamp(floatround(length * 4096.0),0,65535))
	write_short(clamp(floatround(hold * 4096.0),0,65535))
	write_short(FADE_OUT | FADE_STAYOUT)
	write_byte(RAGE_R)
	write_byte(RAGE_G)
	write_byte(RAGE_B)
	write_byte(clamp(alpha,0,255))
	message_end()
}

// a jolt of the screen: amplitude in units, seconds, frequency
shake(id,Float:amplitude,Float:seconds,Float:frequency)
{
	if(!g_MsgShake || !is_user_connected(id) || is_user_bot(id))
		return
	message_begin(MSG_ONE_UNRELIABLE,g_MsgShake,_,id)
	write_short(clamp(floatround(amplitude * 4096.0),0,65535))
	write_short(clamp(floatround(seconds * 4096.0),0,65535))
	write_short(clamp(floatround(frequency * 256.0),0,65535))
	message_end()
}

public PlayerHurt(victim,inflictor,attacker,Float:damage,bits)
{
	if(damage <= 0.0)
		return HAM_IGNORED

	new Float:now = get_gametime(),Float:f = 1.0
	if(g_SpiceUntil[victim] > now)
		f *= 1.0 - float(clamp(get_pcvar_num(p_SpiceResist),0,90)) / 100.0
	if(attacker >= 1 && attacker <= MAX_PLAYERS && attacker != victim && g_SpiceUntil[attacker] > now)
		f *= 1.0 + float(clamp(get_pcvar_num(p_SpiceDamage),0,100)) / 100.0
	if(f == 1.0)
		return HAM_IGNORED

	SetHamParamFloat(4,damage * f)
	return HAM_HANDLED
}

public PlayerKilled(id,killer,gib)
{
	if(g_SpiceUntil[id] > 0.0)
	{
		set_pev(id,pev_max_health,g_SpiceBase[id])
		spice_end(id,true)
		rage(id,RAGE_CLEAR,0,0,0.0)
	}
	g_PRock[id] = 0
	// the body is gone, and what withdrawal took of its health with it; the next body is cut again (PlayerSpawn)
	g_Cut[id] = 0.0
}

public PlayerSpawn(id)
{
	if(is_user_alive(id) && g_Withdraw[id])
	{
		remove_task(id + TASK_RECUT)
		set_task(0.5,"WithdrawRecut",id + TASK_RECUT)
	}
}

public WithdrawRecut(task)
{
	new id = task - TASK_RECUT
	if(g_Withdraw[id])
		withdraw_cut(id)
}

public Float:_SpiceUntil(plugin,params)
{
	new id = get_param(1)
	if(id < 1 || id > MAX_PLAYERS)
		return 0.0

	return g_SpiceUntil[id] > get_gametime() ? g_SpiceUntil[id] : 0.0
}

// callfunc: the whole seconds of his dose that are left, 0 when he is not on Spice
public H9Spice_Left(id)
{
	if(id < 1 || id > MAX_PLAYERS || g_SpiceUntil[id] <= 0.0)
		return 0

	return max(floatround(g_SpiceUntil[id] - get_gametime(),floatround_ceil),0)
}

public _SpiceAddiction(plugin,params)
	return H9Spice_Addiction(get_param(1))

// ---------------------------------------------------------------------------------------------------------------------- the addiction
//
// arp_h9_spice_addiction 1. Each dose adds arp_h9_spice_addict_dose to the character's addiction, 0 to 100, which nothing but a cure takes away. From
// arp_h9_spice_addict_min on he is addicted: every second he plays (alive, in the game, not spectating, and not away: he moved, turned or pressed a key within
// arp_h9_spice_afk seconds) and is not on Spice adds a second to his craving, and a dose sets it back to 0. When the craving reaches its threshold,
// arp_h9_spice_crave_time at addiction 100 and as much longer as the addiction is lower (50: twice), WITHDRAWAL begins: his most health is
// arp_h9_spice_withdraw_health percent lower, his hunger grows at arp_h9_spice_withdraw_hunger percent of ARP_HungerMod's rate (where hunger grows: not on an adventure
// map), a fit now and then (a red flicker and a jolt of the screen, every arp_h9_spice_fit_min to _max seconds) and a growl now and then that the players near him hear
// (every arp_h9_spice_growl_min to _max seconds, at arp_h9_spice_growl_volume). It lasts until a dose, a cure or a death of the craving; a death does not end it.
// The Needs panel has a row "Spice" with the addiction (once there is any), and "Craving Spice" from three quarters of the threshold, "Spice withdrawal" in it.
//
// THE CURE takes the addiction, the craving and the withdrawal away: a doctor NPC (ARP_NPCs, the row "Cure addiction"), msscript's field doctor (the server command
// arp_h9_spice_cure), both for arp_h9_spice_cure_price from the wallet, or the item Clarity Serum.
//
// KEPT with the character: the table arp_h9_spice (authid, addiction, craving) under the key ARP keeps his rows under, read when he has loaded (Player_Ready) and
// written when ARP saves him (Player_Save), as ARP_HungerMod keeps thirst (a map whose users table is not arp_users has one named after it). A central character's are
// in its data instead, the key "addiction" ("<addiction> <craving>"), which ARP_H9Central reads and writes with H9Central_AddictLoad and H9Central_AddictGet; the table
// is not written for him then.

bool:addict_on()
	return get_pcvar_num(p_Addict) && get_pcvar_num(p_On) ? true : false

bool:addicted(id)
	return g_Addict[id] >= max(get_pcvar_num(p_AddMin),1)

// seconds of craving to withdrawal, at his addiction
crave_limit(id)
	return floatround(float(max(get_pcvar_num(p_CraveTime),60)) * 100.0 / float(clamp(g_Addict[id],1,100)))

// a dose: more addiction, no craving, no withdrawal
addict_dose(id)
{
	if(!addict_on() || g_AddKnown[id] == 1)
		return

	new bool:was = addicted(id)
	g_Addict[id] = clamp(g_Addict[id] + max(get_pcvar_num(p_AddDose),0),0,100)
	g_Crave[id] = 0
	g_Told[id] &= ~TOLD_CRAVE
	if(g_Withdraw[id])
	{
		withdraw_end(id)
		ARP_ClientPrint(id,"The Spice quiets the withdrawal, for now.")
	}
	else if(!was && addicted(id))
		ARP_ClientPrint(id,"The Spice has its hooks in you: you are addicted. Without a dose now and then you will crave it.")
}

public AddictTick()
{
	if(!addict_on())
		return

	new Float:now = get_gametime(),Float:afk = float(max(get_pcvar_num(p_Afk),10))
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue
		look(id,now)
		if(!is_user_alive(id) || pev(id,pev_iuser1) || !ARP_PlayerReady(id) || g_AddKnown[id] == 1)
			continue

		// a dose holds the craving back
		if(g_SpiceUntil[id] > 0.0)
		{
			g_Crave[id] = 0
			continue
		}
		if(!addicted(id))
		{
			if(g_Withdraw[id])
				withdraw_end(id)
			continue
		}
		new limit = crave_limit(id)
		if(now - g_Active[id] <= afk && g_Crave[id] < limit * 4)
			g_Crave[id]++

		if(g_Withdraw[id])
			withdraw_fx(id,now)
		else if(g_Crave[id] >= limit)
			withdraw_start(id,now)
		else if(!(g_Told[id] & TOLD_CRAVE) && g_Crave[id] * 4 >= limit * 3)
		{
			g_Told[id] |= TOLD_CRAVE
			ARP_ClientPrint(id,"You crave Spice. Without a dose withdrawal comes soon.")
		}
	}
}

// whether he is at his keys: a key held, or his view turned since the last look
look(id,Float:now)
{
	new Float:v[3],keys = (pev(id,pev_button) | pev(id,pev_oldbuttons)) & (IN_ATTACK|IN_ATTACK2|IN_JUMP|IN_DUCK|IN_FORWARD|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT|IN_RELOAD)
	pev(id,pev_v_angle,v)
	if(keys || floatabs(v[0] - g_Look[id][0]) > 0.5 || floatabs(v[1] - g_Look[id][1]) > 0.5)
		g_Active[id] = now
	g_Look[id] = v
}

withdraw_start(id,Float:now)
{
	g_Withdraw[id] = true
	g_HungerOwed[id] = 0.0
	withdraw_cut(id)
	fit(id)
	g_FitAt[id] = now + between(p_FitMin,p_FitMax)
	g_GrowlAt[id] = now + random_float(3.0,10.0)
	ARP_ClientPrint(id,"Spice withdrawal: less health, more hunger, and fits of rage, until a dose, a doctor's cure or a Clarity Serum.")
}

withdraw_end(id)
{
	if(!g_Withdraw[id])
		return

	g_Withdraw[id] = false
	g_HungerOwed[id] = 0.0
	remove_task(id + TASK_RECUT)
	withdraw_uncut(id)
}

// seconds between the cvars' least and most
Float:between(pmin,pmax)
{
	new lo = max(get_pcvar_num(pmin),5),hi = max(get_pcvar_num(pmax),5)
	return random_float(float(min(lo,hi)),float(max(lo,hi)))
}

// his most health is lower, and his health no more than it
withdraw_cut(id)
{
	if(!is_user_alive(id) || g_Cut[id] > 0.0)
		return

	new Float:most,Float:hp
	pev(id,pev_max_health,most)
	if(most <= 0.0)
		most = 100.0
	new Float:cut = most * float(clamp(get_pcvar_num(p_WdHealth),0,90)) / 100.0
	if(cut <= 0.0)
		return

	g_Cut[id] = cut
	set_pev(id,pev_max_health,most - cut)
	pev(id,pev_health,hp)
	if(hp > most - cut)
		set_pev(id,pev_health,floatmax(most - cut,1.0))
}

// ... and as it was (his health is not raised)
withdraw_uncut(id)
{
	if(g_Cut[id] > 0.0 && is_user_alive(id))
	{
		new Float:most
		pev(id,pev_max_health,most)
		set_pev(id,pev_max_health,most + g_Cut[id])
	}
	g_Cut[id] = 0.0
}

withdraw_fx(id,Float:now)
{
	if(now >= g_FitAt[id])
	{
		fit(id)
		g_FitAt[id] = now + between(p_FitMin,p_FitMax)
	}
	if(now >= g_GrowlAt[id])
	{
		growl(id)
		g_GrowlAt[id] = now + between(p_GrowlMin,p_GrowlMax)
	}

	// the hunger: ARP_HungerMod adds a point every 90 seconds on the average (every 15 seconds one time in six); withdrawal adds the rest of its rate
	if(p_Hunger && get_pcvar_num(p_Hunger) && hunger_here())
	{
		g_HungerOwed[id] += float(max(get_pcvar_num(p_WdHunger) - 100,0)) / 100.0 / 90.0
		if(g_HungerOwed[id] >= 1.0)
		{
			new n = floatround(g_HungerOwed[id],floatround_floor)
			g_HungerOwed[id] -= float(n)
			ARP_SetUserHunger(id,min(ARP_GetUserHunger(id) + n,100))
		}
	}
}

// hunger grows on roleplay maps only (ARP_HungerMod's HungerHere)
bool:hunger_here()
	return !cvar_exists("arp_h9_adventure_on") || !get_cvar_num("arp_h9_adventure_on")

// a fit: a red flicker, and the screen jolts
fit(id)
{
	rage(id,RAGE_FIT,min(haze_alpha() * 3 / 2,160),12,1.0)
	shake(id,6.0,1.4,140.0)
}

// a growl, from him, for whoever is near
growl(id)
{
	if(!g_Withdraws)
		return

	new k = random_num(0,g_Withdraws - 1)
	for(new i;i < sizeof SND_WITHDRAW;i++)
	{
		if(!g_WithdrawOk[i])
			continue
		if(k-- == 0)
		{
			emit_sound(id,CHAN_VOICE,SND_WITHDRAW[i],float(clamp(get_pcvar_num(p_GrowlVol),0,100)) / 100.0,ATTN_NORM,0,random_num(92,106))
			return
		}
	}
}

// the addiction, the craving and the withdrawal go
addict_cure(id)
{
	withdraw_end(id)
	g_Addict[id] = g_Crave[id] = g_Told[id] = 0
	if(g_CureSnd && is_user_alive(id))
		emit_sound(id,CHAN_ITEM,SND_CURE,0.8,ATTN_NORM,0,PITCH_NORM)
}

// the Clarity Serum: it cures, or is kept when there is nothing to cure
public _Clarity(id,item)
{
	if(!addict_on() || g_AddKnown[id] == 1 || (g_Addict[id] <= 0 && g_Crave[id] <= 0))
	{
		ARP_SetUserItemNum(id,item,ARP_GetUserItemNum(id,item) + 1)
		ARP_ClientPrint(id,"Clarity Serum cures an addiction to Spice. You have none, so you keep it.")
		return
	}

	addict_cure(id)
	ARP_ClientPrint(id,"The Clarity Serum burns the Spice out of your blood: the addiction and its withdrawal are gone.")
}

public _Ichor(id,item)
	ARP_ClientPrint(id,"Abyss Ichor: very rare, from the asteroid's great beasts. A Medical Bench makes Clarity Serum of it, the cure of an addiction to Spice.")

// callfunc (ARP_NPCs, the doctors) and the native ARP_H9SpiceAddiction: his addiction, 0 to 100; -1 when there is no addiction on this server
public H9Spice_Addiction(id)
{
	if(!addict_on())
		return -1
	if(id < 1 || id > MAX_PLAYERS || g_AddKnown[id] == 1)
		return 0

	return g_Addict[id] > 0 ? g_Addict[id] : (g_Crave[id] > 0 ? 1 : 0)
}

// callfunc (ARP_NPCs, the doctors) and arp_h9_spice_cure (msscript's field doctor): a doctor's cure, paid from his wallet when pay is 1. 1: cured; 0: there was
// nothing to cure; -1: he cannot pay (the chat says so); -2: there is no addiction on this server
public H9Spice_Cure(id,pay)
{
	if(!addict_on() || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return -2
	if(g_AddKnown[id] == 1 || (g_Addict[id] <= 0 && g_Crave[id] <= 0))
	{
		ARP_ClientPrint(id,"You are not addicted to anything.")
		return 0
	}
	new price = max(get_pcvar_num(p_CurePrice),0)
	if(pay && price > 0)
	{
		new cash = ARP_GetUserWallet(id)
		if(cash < price)
		{
			ARP_ClientPrint(id,"The cure of an addiction costs $%d. You have $%d.",price,max(cash,0))
			return -1
		}
		ARP_SetUserWallet(id,cash - price)
	}

	addict_cure(id)
	ARP_ClientPrint(id,"The doctor flushes the Spice out of your blood: the addiction and its withdrawal are gone.")
	return 1
}

// The second HUD: a row "Spice Addiction" with the addiction in the Needs panel, once he is addicted (arp_h9_spice_addict_min); under it "Spice withdrawal", or "Craving Spice" from three quarters of the way
public EventHudRender(Name[],Data[],Len)
{
	new id = Data[0]
	if(Data[1] != HUD_SEC || !addict_on() || !is_user_alive(id) || !ARP_PlayerReady(id) || g_AddKnown[id] == 1 || !addicted(id))
		return

	ARP_AddNeedItem(id,"Spice Addiction",g_Addict[id])
	if(g_Withdraw[id])
		ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_STATUS,"Spice withdrawal")
	else if(addicted(id) && g_Crave[id] * 4 >= crave_limit(id) * 3)
		ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_STATUS,"Craving Spice")
}

// ---------------------------------------------------------------------------------------------------------------------- the addiction kept

// the key of his character, the one ARP keeps his rows under; none for a bot and an authid ARP keeps no character under (as ARP_HungerMod's thirst_key)
add_key(id,key[],len)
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

add_db_fail(const what[],const why[])
{
	if(get_gametime() >= g_AddFailUntil)
		log_amx("[ARP] mining: the database failed (%s: %s): Spice addiction is not read or stored for now",what,why)
	g_AddFailUntil = get_gametime() + ADD_BACKOFF
}

// the table, made once: arp_h9_spice, and for a map whose users table is not arp_users that table's name after it
bool:add_db_table()
{
	if(g_AddMade)
		return true

	new users[64]
	ARP_GetTable(USERS,users,charsmax(users))
	copy(g_AddTable,charsmax(g_AddTable),"arp_h9_spice")
	if(!equali(users,"arp_users"))
	{
		new n = strlen(g_AddTable)
		g_AddTable[n++] = '_'
		for(new i;users[i] && n < charsmax(g_AddTable);i++)
		{
			new c = users[i]
			if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')
				g_AddTable[n++] = c
		}
		g_AddTable[n] = 0
	}

	new err,msg[128],Handle:db = SQL_Connect(ARP_SqlHandle(),err,msg,charsmax(msg))
	if(db == Empty_Handle || err)
	{
		add_db_fail("connect",msg)
		return false
	}
	new query[300]
	formatex(query,charsmax(query),ARP_SqlMode() == MYSQL ? ADD_SQL_TABLE_MYSQL : ADD_SQL_TABLE_SQLITE,g_AddTable)
	new Handle:st = SQL_PrepareQuery(db,"%s",query),bool:ok = SQL_Execute(st) ? true : false
	if(!ok)
		SQL_QueryError(st,msg,charsmax(msg))
	SQL_FreeHandle(st)
	SQL_FreeHandle(db)
	if(!ok)
	{
		add_db_fail("create",msg)
		return false
	}
	g_AddMade = 1
	return true
}

bool:add_db_ready()
{
	if(!addict_on() || get_gametime() < g_AddFailUntil || ARP_SqlHandle() == Empty_Handle)
		return false
	return add_db_table()
}

// his row is asked for; the answer is AddDbRead
add_ask(id)
{
	if(!g_AddKey[id][0] || g_AddCentral[id] || !add_db_ready())
		return

	new key[72],query[200],data[3]
	copy(key,charsmax(key),g_AddKey[id])
	ARP_SqlEscape(key,charsmax(key))
	formatex(query,charsmax(query),ADD_SQL_READ,g_AddTable,key)
	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = g_AddSeq[id]
	g_AddKnown[id] = 1
	ARP_CleverQuery(ARP_SqlHandle(),"AddDbRead",query,data,3)
}

public AddDbRead(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || get_user_userid(id) != data[1] || g_AddSeq[id] != data[2] || g_AddKnown[id] != 1)
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		g_AddKnown[id] = 0
		add_db_fail("read",error)
		return PLUGIN_CONTINUE
	}
	if(SQL_NumResults(query) > 0)
	{
		g_Addict[id] = clamp(SQL_ReadResult(query,0),0,100)
		g_Crave[id] = max(SQL_ReadResult(query,1),0)
	}
	g_AddKnown[id] = 2
	return PLUGIN_CONTINUE
}

add_save(id)
{
	if(id < 1 || id > MAX_PLAYERS || g_AddKnown[id] != 2 || g_AddCentral[id] || !g_AddKey[id][0] || !add_db_ready())
		return

	new key[72],query[220]
	copy(key,charsmax(key),g_AddKey[id])
	ARP_SqlEscape(key,charsmax(key))
	formatex(query,charsmax(query),ARP_SqlMode() == MYSQL ? ADD_SQL_PUT_MYSQL : ADD_SQL_PUT_SQLITE,g_AddTable,key,g_Addict[id],g_Crave[id])
	ARP_CleverQuery(ARP_SqlHandle(),"AddDbDone",query)
}

public AddDbDone(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		add_db_fail("write",error)
	return PLUGIN_CONTINUE
}

public EventPlayerReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || g_AddKnown[id] || g_AddCentral[id] || !addict_on())
		return PLUGIN_CONTINUE

	add_key(id,g_AddKey[id],charsmax(g_AddKey[]))
	add_ask(id)
	return PLUGIN_CONTINUE
}

public EventPlayerSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	add_save(Data[0])
	return PLUGIN_CONTINUE
}

// ARP_H9Central (callfunc): a central character is in play, and its data's "addiction" is this ("<addiction> <craving>", "" for none)
public H9Central_AddictLoad(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	withdraw_end(id)
	g_AddCentral[id] = true
	g_AddKnown[id] = 2
	g_AddSeq[id]++
	g_Told[id] = 0
	new a[8],c[12]
	parse(text,a,charsmax(a),c,charsmax(c))
	g_Addict[id] = clamp(str_to_num(a),0,100)
	g_Crave[id] = max(str_to_num(c),0)
	return 0
}

// ... and what to save: 1 and the text, 0 for none (the key is taken out), -1 when this server has no addiction (the key is left as it is)
public H9Central_AddictGet(id,text[],len)
{
	text[0] = 0
	if(id < 1 || id > MAX_PLAYERS || !addict_on() || !g_AddCentral[id])
		return -1
	if(g_Addict[id] <= 0 && g_Crave[id] <= 0)
		return 0

	formatex(text,len,"%d %d",g_Addict[id],g_Crave[id])
	return 1
}

// ... the central character is no longer in play: the player goes on with his local one, whose row is read
public H9Central_AddictDrop(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	withdraw_end(id)
	g_AddCentral[id] = false
	g_Addict[id] = g_Crave[id] = g_Told[id] = 0
	g_AddKnown[id] = 0
	g_AddSeq[id]++
	if(addict_on() && is_user_connected(id) && ARP_PlayerReady(id))
	{
		add_key(id,g_AddKey[id],charsmax(g_AddKey[]))
		add_ask(id)
	}
	return 0
}

// arp_h9_spice_addict <player> [addiction] [craving]: says, or sets, his addiction
public CmdAddict(id,level,cid)
{
	if(!cmd_access(id,level,cid,2))
		return PLUGIN_HANDLED

	new arg[32]
	read_argv(1,arg,charsmax(arg))
	new who = cmd_target(id,arg,CMDTARGET_ALLOW_SELF)
	if(!who)
		return PLUGIN_HANDLED

	if(read_argc() > 2)
	{
		read_argv(2,arg,charsmax(arg))
		g_Addict[who] = clamp(str_to_num(arg),0,100)
		if(read_argc() > 3)
		{
			read_argv(3,arg,charsmax(arg))
			g_Crave[who] = max(str_to_num(arg),0)
		}
		if(g_AddKnown[who] == 1)
			g_AddKnown[who] = 2
		if(!addicted(who) || g_Crave[who] < crave_limit(who))
			withdraw_end(who)
		g_Told[who] = 0
	}
	new name[32]
	get_user_name(who,name,charsmax(name))
	console_print(id,"%s: arp_h9_spice_addiction %d; addiction %d (addicted from %d), craving %d of %d s, %s, %s, %s, row %s",name,get_pcvar_num(p_Addict),g_Addict[who],
		max(get_pcvar_num(p_AddMin),1),g_Crave[who],crave_limit(who),g_Withdraw[who] ? "in withdrawal" : "no withdrawal",g_SpiceUntil[who] > 0.0 ? "on Spice" : "not on Spice",
		get_gametime() - g_Active[who] <= float(max(get_pcvar_num(p_Afk),10)) ? "playing" : "away",g_AddCentral[who] ? "central" : g_AddKnown[who] == 2 ? "read" : g_AddKnown[who] == 1 ? "asked" : "none")
	return PLUGIN_HANDLED
}

// arp_h9_spice_cure <entindex> [ask] (msscript's field doctor): the cure, paid from the wallet; with ask, his addiction (H9Spice_Addiction). The answer is
// arp_h9_spice_cure_got: 1 cured, 0 nothing to cure, -1 he cannot pay, -2 no addiction on this server, -3 no such player; with ask 0 to 100, or -2
public CmdCure()
{
	new arg[8],got
	read_argv(1,arg,charsmax(arg))
	new id = str_to_num(arg)
	read_argv(2,arg,charsmax(arg))
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		got = -3
	else if(equali(arg,"ask"))
		got = H9Spice_Addiction(id) < 0 ? -2 : H9Spice_Addiction(id)
	else
		got = H9Spice_Cure(id,1)
	set_pcvar_num(p_CureGot,got)
	return PLUGIN_HANDLED
}


// ---------------------------------------------------------------------------------------------------------------------- admins

public CmdList(id,level,cid)
{
	if(!cmd_access(id,level,cid,1))
		return PLUGIN_HANDLED

	new Float:now = get_gametime()
	console_print(id,"mining: arp_h9_mining %d, %d crystals, ores and Spice nodes on %s",get_pcvar_num(p_On),g_Rocks,g_Map)
	for(new r;r < g_Rocks;r++)
	{
		if(g_RStage[r] >= 4)
			console_print(id,"  %3d %-9s %6.0f %6.0f %6.0f  broken, grows back in %d s%s",r + 1,g_KWord[g_RKind[r]],g_RAt[r][0],g_RAt[r][1],g_RAt[r][2],floatround(g_RBack[r] - now),g_RAdmin[r] ? "  (put by an admin)" : "")
		else
			console_print(id,"  %3d %-9s %6.0f %6.0f %6.0f  work %.1f of %.0f s%s",r + 1,g_KWord[g_RKind[r]],g_RAt[r][0],g_RAt[r][1],g_RAt[r][2],g_RWork[r],g_KTough[g_RKind[r]],g_RAdmin[r] ? "  (put by an admin)" : "")
	}
	for(new k;k < KINDS;k++)
		console_print(id,"  [%s] item %d, $%d, %.0f s, regrow %d s, yield %d-%d, heard %d, contraband %d, fine %d",g_KWord[k],g_KItem[k],g_KPrice[k],g_KTough[k],g_KRegrow[k],g_KYield[k][0],g_KYield[k][1],g_KLoud[k],g_KContra[k],k == SPICE ? get_pcvar_num(p_SpiceFine) : g_KFine[k])

	return PLUGIN_HANDLED
}

public CmdRegrow(id,level,cid)
{
	if(!cmd_access(id,level,cid,1))
		return PLUGIN_HANDLED

	for(new r;r < g_Rocks;r++)
		rock_whole(r)
	console_print(id,"mining: the %d crystals, ores and Spice nodes of %s are whole again",g_Rocks,g_Map)

	return PLUGIN_HANDLED
}

public CmdAdd(id,level,cid)
{
	if(!cmd_access(id,level,cid,2) || !id)
		return PLUGIN_HANDLED

	new word[16]
	read_argv(1,word,charsmax(word))
	new k = kind_word(word)
	if(k < 0)
	{
		console_print(id,"mining: quartz, azurite, verdite, aurite, pyrope, voidstone, spice, iron, copper, tin, silver, titanium, iridium or coal")
		return PLUGIN_HANDLED
	}
	if(!get_pcvar_num(p_On))
	{
		console_print(id,"mining: arp_h9_mining is 0")
		return PLUGIN_HANDLED
	}
	// the models are precached only on a map whose crystals.ini has their kind
	if(!has_model(k))
	{
		console_print(id,"mining: this map has no %s in configs\arp\maps\%s\crystals.ini, so its model was not loaded: add a line there and change the map",k == SPICE ? "spice" : k >= ORE ? "ore" : "crystal",g_Map)
		return PLUGIN_HANDLED
	}

	new Float:from[3],Float:to[3],Float:ofs[3],Float:ang[3],Float:at[3]
	pev(id,pev_origin,from)
	pev(id,pev_view_ofs,ofs)
	pev(id,pev_v_angle,ang)
	engfunc(EngFunc_MakeVectors,ang)
	global_get(glb_v_forward,to)
	for(new i;i < 3;i++)
	{
		from[i] += ofs[i]
		to[i] = from[i] + to[i] * 400.0
	}
	engfunc(EngFunc_TraceLine,from,to,0,id,0)
	get_tr2(0,TR_vecEndPos,at)

	new r = rock_add(k,at,random_float(0.0,360.0))
	if(r < 0)
	{
		console_print(id,"mining: no more can stand on this map")
		return PLUGIN_HANDLED
	}
	g_RAdmin[r] = true
	if(k == SPICE)
		console_print(id,"mining: Spice stands at %.0f %.0f %.0f until the map changes. For good: spice %.0f %.0f %.0f in the map's crystals.ini",g_RAt[r][0],g_RAt[r][1],g_RAt[r][2],g_RAt[r][0],g_RAt[r][1],g_RAt[r][2])
	else
		console_print(id,"mining: a %s stands at %.0f %.0f %.0f until the map changes. For good: %s %s %.0f %.0f %.0f in the map's crystals.ini",g_KName[k],g_RAt[r][0],g_RAt[r][1],g_RAt[r][2],k >= ORE ? "ore" : "crystal",g_KWord[k],g_RAt[r][0],g_RAt[r][1],g_RAt[r][2])

	return PLUGIN_HANDLED
}

public CmdReload()
{
	kinds_read()
	server_print("mining: configs\arp\crystals.ini read again")

	return PLUGIN_HANDLED
}
