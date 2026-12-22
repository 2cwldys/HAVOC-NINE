// the menus of menu_create as panels (ApolloRP_VGui.inc)
#define ARPVGUI_PAGED

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <sqlx>
#include <ApolloRP>
#include <ApolloRP_Items>
#include <ApolloRP_Player>
#include <ApolloRP_SQL>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_VGui>
#include <ApolloRP_H9Craft>
#include <ApolloRP_H9Piece>
#include <h9_sphere>

// H9: ARP_H9Craft -- crafting benches (arp_h9_craft 1; needs ARP_Inventory). docs\ARP_CRAFTING.txt is the guide, for players, for who writes recipes and for admins.
//
// RECIPES are read from configs/arp/crafting.ini (a map's own folder may have one) and nothing about them is in this file. arp_h9_craft_reload reads it again.
//
// THE THINGS ON A BENCH never leave the player's items: ARP_Inventory holds them in his cells (ApolloRP_H9Craft.inc), and this plugin knows which of the nine tiles has how
// many of what. Only when a thing is made are they used up, with the price taken and the result given, in one step (ARP_CraftSwap).
//
// KINDS of benches are the section [benches] of crafting.ini: each has a word, an item and a model, and recipes say at which kinds they are made ("bench ="). The first kind is
// the one of a recipe that does not say, and of a bench whose word nobody knows any more.
//
// ITEM NUMBERS. The benches' items and the [items] are registered in the forward ARP_RegisterItems, which ARP_Core runs for every plugin in the order of plugins.ini, and
// ARP_H9Stalls, ARP_H9Mining and ARP_H9Carry register theirs after this plugin. A kind added later would renumber all of theirs, so a [benches] line may end in ", late":
// that bench's item and the [items] of its own file (crafting_<word>.ini) are registered in the LATE STEP, late_items(), from the forward ARP_RegisterLateItems, which
// ARP_Core runs right after ARP_RegisterItems has run in every plugin: they come after every other item, and no number moves (the Smelter and its metals; ARP_H9Mining
// registers the ores the same way, after them). It is still before ARP_Init, so ARP_NPCs' salesmen find them. Items are kept by name, so this is for the numbers of
// docs\ARP_ITEMS.txt and arp_createitems.
//
// BENCHES stand where an admin or a player put them, and stay. Where they are kept: the table arp_h9_benches of ARP's database, or on a central server HAVOC 9's
// (h9web arpbenches.js), the same on every such server. ARP_H9Central asks for them and calls H9Craft_BenchBegin, H9Craft_BenchAdd, H9Craft_BenchEnd and H9Craft_Answer.
//
// DAMAGE. A bench can be shot, blown up and broken (arp_h9_craft_health). What is left of it is kept in percent, for this map: under arp_h9_craft_wear it wears its model's
// skin 1, under half of that skin 2, under arp_h9_craft_smoke it sparks and smokes. At 0 it is out of order until somebody repairs it, or it is gone for good
// (arp_h9_craft_destroy): never one an admin put up, and one whose owner is not on the server only when the cvar says so.
//
// THE SKILL is msscript's Crafting (msscript_craft). Without msscript there is none, and what a recipe asks of it is not asked.
//
// GRADES. The adventure's guns, armour and implants are items of one inventory with Apollo RP's (ApolloRP_H9Gear.inc), each copy with a grade (Worn, Sound, Fine, Prized,
// Singular) and a condition. A recipe's "gear" line makes such a copy: how good it is comes of what went in (the grades and the condition of the gear, or the quality of
// the materials, section [materials]) and of his skill: judge(). msscript rolls the copy (msscript_gear_make). An effect is stronger or weaker the same way.
//
// WHAT A RECIPE ASKS FOR is an item's number, or under 0 an entry of the "wants": a group of [materials], or gear of a script from a grade up. is_it() says whether a
// thing is it, plan() which of the things on the tiles one time uses up.
//
// THE WINDOW is drawn by games of _h9vgui 12 (the user message H9Craft, below); any other game gets a menu of the recipes.

#define TILES 9
#define RECIPES 96                   // of all files together
#define SHOWN 64                     // of one bench, as the window holds them (reTS h9_arpinv_model.h CRAFT_RECIPES)
#define PARTS 8
#define OUTS 4
#define EFFECTS 4
#define SETS 12
#define KINDS 8
#define WORKS 4                      // the sounds of the work in one set
#define BENCHES 64
#define WANTS 32                     // "any of these" and "a gun of this grade", in all recipes
#define MEMBERS 8
#define MATERIALS 64                 // materials with a quality
#define NEED 48                      // what the window shows of a text
#define CRAFT_PROTOCOL 12

#define OP_OPEN 1                    // byte flags (0), short level (-1 none), byte percent, byte recipes, string bench
#define OP_RECIPES 2                 // byte first, byte count, count of { short kind, byte state | 16 for a pattern, string name, string need }
#define OP_GRID 3                    // 9 of { short kind, short count }
#define OP_RESULT 4                  // byte flags (1: they make something, and the rest follows), short kind, short count, short times, short seconds, byte chance, long price, byte level, strings what, effect, why
#define OP_WORK 5                    // short tenths in all (0 none), short tenths done, byte left
#define OP_CLOSE 6                   // byte why
#define OP_SKILL 7                   // short level, byte percent

#define ST_READY 0
#define ST_MISSING 1
#define ST_LEVEL 2

enum { EF_HEAL, EF_ARMOR, EF_HUNGER, EF_THIRST, EF_CREDITS, EF_XP, EF_EVENT }
new const g_EfWord[][] = {"heal","armor","hunger","thirst","credits","xp","event"}
new const g_EfShow[][] = {"HEALTH +%d","ARMOR +%d","HUNGER -%d","THIRST -%d","CREDITS +%d","CRAFTING +%d XP"}

enum { BOOKS_WAIT, BOOKS_LOCAL, BOOKS_CENTRAL }
enum { ASK_NONE, ASK_PUT, ASK_TAKE, ASK_TURN }
enum { OWN_CRAFT, OWN_TURN, OWN_PACK, OWN_FIX, OWN_BOSS }

new const BN_CLASS[] = "arp_h9_bench"
#define BN_MAGIC 0x43524654

new p_On
new p_Bonus
new p_Own
new p_Most
new p_Apart
new p_Reach
new p_Lift
new p_Best
new p_Fade
new p_Gear
new p_Got
new p_Health
new p_Wear
new p_SmokeAt
new p_Destroy
new p_FixPrice
new p_FixTime

new g_Msg

// ---- the kinds of benches
new g_Kinds
new g_KWord[KINDS][16]               // "craft", "gun": in the books, and what a recipe's "bench" says
new g_KName[KINDS][33]               // the item, and the name over the window
new g_KModel[KINDS][64]
new bool:g_KHas[KINDS]               // its model is there
new g_KItem[KINDS]
new bool:g_KLate[KINDS]              // ", late" in [benches]: its item and its file's [items] are registered in the late step

new g_Map[64]
new bool:g_Ready                     // ARP has registered its items: recipes can be read

// ---- the recipes
new g_Recipes
new g_RName[RECIPES][33]
new g_RIn[RECIPES][PARTS]            // what is used up
new g_RInN[RECIPES][PARTS]
new g_RIns[RECIPES]
new g_RKeep[RECIPES][PARTS]          // what has to be there
new g_RKeepN[RECIPES][PARTS]
new g_RKeeps[RECIPES]
new bool:g_RPat[RECIPES]
new g_RPatK[RECIPES][TILES]          // the pattern, moved to the top left
new g_RPatN[RECIPES][TILES]
new g_ROut[RECIPES][OUTS]
new g_ROutN[RECIPES][OUTS]
new g_ROuts[RECIPES]
new g_RFail[RECIPES][OUTS]
new g_RFailN[RECIPES][OUTS]
new g_RFails[RECIPES]
new g_REf[RECIPES][EFFECTS]
new g_REfN[RECIPES][EFFECTS]
new g_REfs[RECIPES]
new g_REvent[RECIPES][32]
new g_RShow[RECIPES][NEED]           // its effects, as the window says them
new g_RSecs[RECIPES]
new g_RChance[RECIPES]
new g_RSkill[RECIPES]
new g_RXp[RECIPES]
new g_RPrice[RECIPES]
new g_RSet[RECIPES]                  // its sounds, -1 none
new g_RBench[RECIPES][40]            // the kinds of benches it is made at, as the file says them
new g_RWhere[RECIPES]                // ... a bit for each
new g_RGear[RECIPES][33]             // the script of the gear it makes ("gear ="); its plain item is the first of what comes out, for the window
new bool:g_RWear[RECIPES]            // that gear has a condition (an implant has none)
new Float:g_RGrade[RECIPES]          // "grade =": so much better than what went in
new g_RBest[RECIPES]                 // "best =": never over this grade, unless something of a better one went in

// ---- what a recipe may ask for besides one item
new g_Wants
new g_WName[WANTS][33]               // a group's name, or the gear's script
new g_WGear[WANTS]                   // 0: a group; else gear from this grade up, 1 any, 2 Worn .. 6 Singular
new g_WText[WANTS][33]
new g_WItem[WANTS][MEMBERS]
new g_WItems[WANTS]
new g_MatK[MATERIALS]                // the quality of a material: 0 as a Worn thing's .. 4 as a Singular one's
new Float:g_MatQ[MATERIALS]
new g_Mats
new const g_Grades[][] = {"Worn","Sound","Fine","Prized","Singular"}

// ---- one time of a recipe, from what lies on the tiles
new g_Use[TILES]                     // plan(): so many leave each tile
new Float:g_JGrade                   // judge(): the grade of the gear it makes
new g_JCond                          // its condition, percent
new g_JMount                         // what is mounted on it, kept from a gun of its kind
new Float:g_JPower                   // how strong its effects are, 1.0 as written

// ---- the recipe that is being read
new g_Bad[160]                       // what is wrong with it
new g_SymC[TILES]                    // its pattern's letters
new g_SymK[TILES]
new g_SymN[TILES]
new g_Syms
new g_Of                // the kind of bench whose file is being read
new g_Rows[3][4]
new g_RowsN

// ---- the sounds
new g_Sets
new g_SName[SETS][16]
new g_SWork[SETS][WORKS][64]
new g_SWorks[SETS]
new g_SDone[SETS][64]
new g_SFail[SETS][64]
new bool:g_SSpark[SETS]             // "set.sparks = yes": sparks fly from the vice with each sound of the work
new g_Smoke                          // the sprite of a failed try

// ---- the benches
new g_Books
new bool:g_BOn[BENCHES]
new g_BNum[BENCHES]                  // its number in the books
new Float:g_BAt[BENCHES][3]          // the middle of its underside
new g_BYaw[BENCHES]
new g_BKind[BENCHES][16]
new g_BK[BENCHES]                    // ... the number of that kind
new g_BOwner[BENCHES][36]            // the owner's character key, "" for one an admin put up
new g_BName[BENCHES][33]
new g_BEnt[BENCHES]
new bool:g_BSeen[BENCHES]            // while the central list comes in
new g_BShip[BENCHES]                 // aboard the ship with this number (ARP_H9Ships keeps it, and it goes where the ship goes), 0 on the map
new g_BSlot[BENCHES]                 // ... its number in that ship. g_BNum is then -(ship * 16 + slot)
new g_NextNum = 1
new g_Waiting[MAX_PLAYERS + 1]       // what he asked of the central books (ASK_...)
new g_WaitKind[MAX_PLAYERS + 1]      // ... about a bench of this kind
new g_Asker                          // the admin who asked for a bench last

// ---- what is left of them, and who repairs one
new Float:g_BHp[BENCHES]             // percent, 0: out of order
new Float:g_BSmoke[BENCHES]          // when it next sparks and smokes
new Float:g_BTold[BENCHES]           // when its owner was last told that it is hit
new g_BFix[BENCHES]                  // who repairs it, 0 nobody
new Float:g_FixFrom[BENCHES]
new Float:g_FixTo[BENCHES]
new Float:g_FixNext[BENCHES]         // the next spark and sound of it
new Float:g_FixSpot[BENCHES][3]
new Float:g_FixHp[BENCHES]
new g_FixLeft[BENCHES]
new g_Fixing[MAX_PLAYERS + 1]        // the bench he repairs + 1
new const g_FixSnd[][] = {"buttons/spark1.wav","buttons/spark5.wav","buttons/lever1.wav","debris/metal2.wav","debris/metal4.wav"}
new const g_HitSnd[][] = {"debris/metal1.wav","debris/metal3.wav","debris/wood1.wav","debris/wood2.wav"}
new const g_GoneSnd[][] = {"debris/bustmetal1.wav","debris/bustcrate2.wav"}
new bool:g_FixOk[sizeof g_FixSnd]
new bool:g_HitOk[sizeof g_HitSnd]
new bool:g_GoneOk[sizeof g_GoneSnd]
new g_Black                          // black smoke
new g_Boom
new g_GibMetal
new g_GibWood

// ---- who is at one
new g_At[MAX_PLAYERS + 1]            // the bench + 1
new bool:g_Win[MAX_PLAYERS + 1]      // in the window, not the menu
new g_TK[MAX_PLAYERS + 1][TILES]
new g_TN[MAX_PLAYERS + 1][TILES]
new g_Pick[MAX_PLAYERS + 1]          // the recipe he clicked, -1
new g_Makes[MAX_PLAYERS + 1]         // what the tiles make, -1
new g_Times[MAX_PLAYERS + 1]
new g_Order[MAX_PLAYERS + 1][RECIPES]
new g_Orders[MAX_PLAYERS + 1]
new g_Level[MAX_PLAYERS + 1]
new g_Pct[MAX_PLAYERS + 1]
new g_Left[MAX_PLAYERS + 1]          // how many are still to be made, 0: no work
new Float:g_From[MAX_PLAYERS + 1]
new Float:g_To[MAX_PLAYERS + 1]
new Float:g_Spot[MAX_PLAYERS + 1][3]
new Float:g_Hp[MAX_PLAYERS + 1]
new Float:g_Noise[MAX_PLAYERS + 1]
new Float:g_Look[MAX_PLAYERS + 1]
new g_LookAt[MAX_PLAYERS + 1]

// ---- what his window has still to be told
#define TELL_OPEN 1
#define TELL_GRID 2
#define TELL_RESULT 4
#define TELL_WORK 8
#define TELL_SKILL 16
#define TELL_LIST 32
new g_Seq[MAX_PLAYERS + 1]
new g_Tell[MAX_PLAYERS + 1]
new g_Told[MAX_PLAYERS + 1][RECIPES] // a signature of each recipe's line, -1: not told
new Float:g_Check[MAX_PLAYERS + 1]

public plugin_natives()
{
	set_module_filter("ModuleFilter")
	set_native_filter("NativeFilter")
}

public ModuleFilter(const library[])
	return equal(library,"arp_inventory") ? PLUGIN_HANDLED : PLUGIN_CONTINUE

// without ARP_H9PiecePay nobody is paid for crafting (h9_piece_work asks only when it runs)
public NativeFilter(const name[],index,trap)
	return (!trap && (equal(name,"ARP_Craft",9) || equal(name,"ARP_H9AddEarned"))) ? PLUGIN_HANDLED : PLUGIN_CONTINUE

public plugin_precache()
{
	get_mapname(g_Map,charsmax(g_Map))
	arpvgui_precache()
	g_Msg = engfunc(EngFunc_RegUserMsg,"H9Craft",-1)

	if(!h9_cfg_num("arp_h9_craft",0))
		return

	kinds_read()
	for(new k;k < g_Kinds;k++)
	{
		g_KHas[k] = bool:file_exists(g_KModel[k],true)
		if(g_KHas[k])
			engfunc(EngFunc_PrecacheModel,g_KModel[k])
		else
			log_amx("[ARP] crafting: %s is missing: no %s can stand",g_KModel[k],g_KName[k])
	}

	g_Smoke = engfunc(EngFunc_PrecacheModel,"sprites/steam1.spr")
	g_Black = extra("sprites/black_smoke1.spr")
	g_Boom = extra("sprites/zerogxplode.spr")
	g_GibMetal = extra("models/metalplategibs.mdl")
	g_GibWood = extra("models/woodgibs.mdl")
	for(new i;i < sizeof g_FixSnd;i++)
		g_FixOk[i] = heard(g_FixSnd[i])
	for(new i;i < sizeof g_HitSnd;i++)
		g_HitOk[i] = heard(g_HitSnd[i])
	for(new i;i < sizeof g_GoneSnd;i++)
		g_GoneOk[i] = heard(g_GoneSnd[i])

	sounds_read()
}

// a sprite, a model or a sound that may be missing
extra(const file[])
	return file_exists(file,true) ? engfunc(EngFunc_PrecacheModel,file) : 0

bool:heard(const sample[])
{
	new path[80]
	formatex(path,charsmax(path),"sound/%s",sample)
	if(!file_exists(path,true))
		return false
	engfunc(EngFunc_PrecacheSound,sample)

	return true
}

public plugin_init()
{
	register_plugin("ARP - H9 Crafting","1.0","HAVOC 9")
	arpvgui_init("arpcraft")

	// 1: crafting benches. 0: none are sold, stand or work (stock ARP)
	p_On = register_cvar("arp_h9_craft","0")
	// percent of a chance for each Crafting level above what a recipe asks
	p_Bonus = register_cvar("arp_h9_craft_skill_bonus","1")
	// benches of one character and of one map, and the units between two
	p_Own = register_cvar("arp_h9_craft_own","1")
	p_Most = register_cvar("arp_h9_craft_map","24")
	p_Apart = register_cvar("arp_h9_craft_apart","128")
	// how near he has to stay
	p_Reach = register_cvar("arp_h9_craft_reach","110")

	// hundredths of a grade for each Crafting level above what a recipe asks, and the best grade a bench makes of worse things (0 Worn .. 4 Singular)
	p_Lift = register_cvar("arp_h9_craft_skill_grade","5")
	p_Best = register_cvar("arp_h9_craft_best","3")
	// percent less experience for each Crafting level above what a recipe asks, down to a tenth
	p_Fade = register_cvar("arp_h9_craft_xp_fade","15")

	// the damage that breaks a whole bench, 0: nothing hurts one
	p_Health = register_cvar("arp_h9_craft_health","1000")
	// percent of it left: under this it looks damaged, under half of this wrecked; and under which it sparks and smokes. 0: never
	p_Wear = register_cvar("arp_h9_craft_wear","66")
	p_SmokeAt = register_cvar("arp_h9_craft_smoke","33")
	// a player's bench at 0: 0 it only breaks down, 1 it is gone for good while its owner is on the server and else breaks down, 2 it is always gone
	p_Destroy = register_cvar("arp_h9_craft_destroy","1")
	// what repairing one from 0 costs (less of it, less), and the seconds that takes
	p_FixPrice = register_cvar("arp_h9_craft_repair_price","5000")
	p_FixTime = register_cvar("arp_h9_craft_repair_time","20")
	RegisterHam(Ham_TakeDamage,"info_target","BenchHurt")
	RegisterHam(Ham_TraceAttack,"info_target","BenchTraced",1)

	register_concmd("arp_h9_bench_add","CmdAdd",_,"[kind] - puts a bench up before you, for good: craft, gun, medical (crafting.ini)")
	register_concmd("arp_h9_bench_remove","CmdRemove",_,"[number] - takes the bench you look at away, or the one with this number")
	register_concmd("arp_h9_bench_turn","CmdTurn",_,"[number] - turns the bench you look at by a quarter, or the one with this number")
	register_concmd("arp_h9_bench_list","CmdList",_,"- the crafting benches of this map")
	register_srvcmd("arp_h9_craft_reload","CmdReload",-1,"- reads crafting.ini and the benches' own files again")
	register_srvcmd("arp_h9_craft_list","CmdRecipes",-1,"- the recipes that were read")

	set_task(0.1,"Tick",0,"",0,"b")
	set_task(1.0,"BooksTick",0,"",0,"b")
}

public ARP_Error(const Reason[])
	pause("d")

public ARP_Init()
	ARP_RegisterPlugin("H9 Crafting","1.0","HAVOC 9","Crafting benches")

public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_craft",0))
		return

	kinds_read()
	for(new k;k < g_Kinds;k++)
		if(!g_KLate[k])
			g_KItem[k] = ARP_RegisterItem(g_KName[k],"_Bench","Use it to set it down before you. It stays, and anybody can craft at it.",0)
	items_read(false)
}

// THE LATE STEP (ARP_Core's forward ARP_RegisterLateItems, from its precache, before this plugin's): the late benches and their files' [items], after every item of
// ARP_RegisterItems, so that no item's number moves. See ITEM NUMBERS at the top
public ARP_RegisterLateItems()
	late_items()

late_items()
{
	if(!h9_cfg_num("arp_h9_craft",0))
		return

	get_mapname(g_Map,charsmax(g_Map))
	kinds_read()

	for(new k;k < g_Kinds;k++)
		if(g_KLate[k])
			g_KItem[k] = ARP_RegisterItem(g_KName[k],"_Bench","Use it to set it down before you. It stays, and anybody can craft at it.",0)
	items_read(true)
}

// "Use" on a material
public _Material(id,item)
	ARP_ClientPrint(id,"That is a material. Use it at a crafting bench.")

public plugin_cfg()
{
	g_Ready = true
	recipes_read()
}

bool:on()
	return g_Ready && get_pcvar_num(p_On) != 0

// A plugin that is in the list and runs. A call into one that did not load would end the caller's function
bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

bool:central_begin(const func[])
	return runs("ARP_H9Central.amxx") && callfunc_begin(func,"ARP_H9Central.amxx") == 1

// ---------------------------------------------------------------------------------------------------------------------- crafting.ini

// The files. n 0: crafting.ini, what all benches share. n 1 and up: the file of a kind of bench, crafting_<word>.ini. Each is the map's own where the map's folder has
// it, else the one of every map (main: always that one). False: it is not there
bool:ini_path(n,path[],len,bool:main = false)
{
	new dir[96],name[40]
	get_configsdir(dir,charsmax(dir))
	if(n)
		formatex(name,charsmax(name),"crafting_%s.ini",g_KWord[n - 1])
	else
		name = "crafting.ini"
	formatex(path,len,"%s/arp/maps/%s/%s",dir,g_Map,name)
	if(main || !file_exists(path))
		formatex(path,len,"%s/arp/%s",dir,name)

	return bool:file_exists(path)
}

ini_open(n,bool:main = false)
{
	new path[200]
	if(ini_path(n,path,charsmax(path),main))
		return fopen(path,"rt")

	log_amx("[ARP] crafting: %s is not there",path)

	return 0
}

// The files this map's recipes came from, for h9_presence's report: havoc9.org holds them against the official ones before it lets a server use the central characters
files_tell()
{
	if(!runs("h9_presence.amxx") || callfunc_begin("H9Presence_FilesBegin","h9_presence.amxx") != 1)
		return
	callfunc_end()
	if(!get_pcvar_num(p_On))
		return

	new path[200]
	for(new n;n <= g_Kinds;n++)
		for(new own;own < 2;own++)
		{
			// the map's own, and the one of every map: its [items] and [benches] hold beside it
			if(!ini_path(n,path,charsmax(path),bool:!own) || (own && contain(path,"/maps/") < 0))
				continue
			if(callfunc_begin("H9Presence_File","h9_presence.amxx") == 1)
			{
				callfunc_push_str(path)
				callfunc_end()
			}
		}
}

// one line without its comment: from a ; at its start, or one after a space
bool:ini_line(f,line[],len)
{
	if(!fgets(f,line,len))
		return false

	trim(line)
	new bool:quoted
	for(new i;line[i];i++)
	{
		if(line[i] == '"')
			quoted = !quoted
		else if(line[i] == ';' && !quoted && (!i || line[i - 1] == ' ' || line[i - 1] == '^t'))
		{
			line[i] = 0
			break
		}
	}
	trim(line)

	return true
}

// "key = value" apart; false without a =
bool:ini_split(const line[],key[],klen,value[],vlen)
{
	new at = contain(line,"=")
	if(at < 1)
		return false

	copy(key,min(klen,at),line)
	copy(value,vlen,line[at + 1])
	trim(key)
	trim(value)
	strtolower(key)

	return true
}

sound_add(to[],len,const name[])
{
	new path[96]
	formatex(path,charsmax(path),"sound/%s",name)
	if(!file_exists(path,true))
	{
		log_amx("[ARP] crafting: there is no %s",path)
		return 0
	}
	copy(to,len,name)
	precache_sound(to)

	return 1
}

// The section [sounds]: its sounds can only be made known to the games as the map loads
sounds_read()
	for(new n;n <= g_Kinds;n++)
		sounds_from(ini_open(n))

sounds_from(f)
{
	new line[256],key[40],value[200],part[64],bool:here
	if(!f)
		return

	while(ini_line(f,line,charsmax(line)))
	{
		if(line[0] == '[')
		{
			here = bool:equali(line,"[sounds]")
			continue
		}
		if(!here || !ini_split(line,key,charsmax(key),value,charsmax(value)))
			continue

		new dot = contain(key,"."),s = -1
		if(dot < 1)
			continue
		key[dot] = 0
		for(new i;i < g_Sets;i++)
			if(equal(g_SName[i],key))
				s = i
		if(s < 0)
		{
			if(g_Sets >= SETS)
				continue
			s = g_Sets++
			copy(g_SName[s],charsmax(g_SName[]),key)
		}

		if(equal(key[dot + 1],"sparks"))
		{
			g_SSpark[s] = equali(value,"yes") || str_to_num(value) > 0
			continue
		}
		while(value[0])
		{
			strtok(value,part,charsmax(part),value,charsmax(value),',',0)
			trim(part)
			trim(value)
			if(!part[0])
				continue
			if(equal(key[dot + 1],"work"))
			{
				if(g_SWorks[s] < WORKS)
					g_SWorks[s] += sound_add(g_SWork[s][g_SWorks[s]],63,part)
			}
			else if(equal(key[dot + 1],"done"))
				sound_add(g_SDone[s],63,part)
			else if(equal(key[dot + 1],"fail"))
				sound_add(g_SFail[s],63,part)
		}
	}
	fclose(f)
}

// The section [benches] of the file of every map: "gun = Gun Bench, models/arp/gunbench.mdl", and ", late" after the model for a kind registered in the late step.
// Once: Apollo RP may ask for the items before this plugin's own plugin_precache
kinds_read()
{
	if(g_Kinds)
		return
	new f = ini_open(0,true),line[256],word[40],value[200],name[40],model[64],late[16],rest[200],bool:here
	while(f && ini_line(f,line,charsmax(line)))
	{
		if(line[0] == '[')
		{
			here = bool:equali(line,"[benches]")
			continue
		}
		if(!here || !ini_split(line,word,charsmax(word),value,charsmax(value)))
			continue
		strtok(value,name,charsmax(name),rest,charsmax(rest),',',0)
		strtok(rest,model,charsmax(model),late,charsmax(late),',',0)
		trim(name)
		trim(model)
		trim(late)
		new bool:good = name[0] && model[0] && strlen(word) < 16 && strlen(name) < 33 && !equal(word,"any") && kind_of(word) < 0 && g_Kinds < KINDS && (!late[0] || equali(late,"late"))
		for(new i;word[i];i++)
			if(!isalnum(word[i]) && word[i] != '_')
				good = false
		if(!good)
		{
			log_amx("[ARP] crafting: [benches] %s: a word of its own of up to 15 letters = an item's name, a model[, late]; up to %d of them",word,KINDS)
			continue
		}
		g_KLate[g_Kinds] = late[0] != 0
		copy(g_KWord[g_Kinds],charsmax(g_KWord[]),word)
		copy(g_KName[g_Kinds],charsmax(g_KName[]),name)
		copy(g_KModel[g_Kinds++],charsmax(g_KModel[]),model)
	}
	if(f)
		fclose(f)
	if(g_Kinds)
		return

	g_KWord[0] = "craft"
	g_KName[0] = "Crafting Bench"
	g_KModel[0] = "models/arp/craftbench.mdl"
	g_Kinds = 1
}

// the number of a kind by its word, -1 none
kind_of(const word[])
{
	for(new k;k < g_Kinds;k++)
		if(equali(g_KWord[k],word))
			return k

	return -1
}

// the kinds of "bench = craft, gun" as bits
where_read(r,const value[])
{
	new rest[64],word[24],k
	copy(rest,charsmax(rest),value)
	copy(g_RBench[r],charsmax(g_RBench[]),value)
	strtolower(g_RBench[r])
	g_RWhere[r] = 0
	while(rest[0])
	{
		strtok(rest,word,charsmax(word),rest,charsmax(rest),',',0)
		trim(word)
		trim(rest)
		if(equali(word,"any"))
			g_RWhere[r] = -1
		else if((k = kind_of(word)) >= 0)
			g_RWhere[r] |= 1 << k
		else
			bad("bench = %s: [benches] has no such kind",word)
	}
}

// The section [items] of every map's files: materials that nothing else on this server has. They are items like any other, to be given, sold and found.
// late: the files of the late kinds alone (the late step); else crafting.ini and the files of the others (the forward)
items_read(bool:late)
{
	new made
	for(new n;n <= g_Kinds;n++)
		if((n > 0 && g_KLate[n - 1]) == late)
			items_from(ini_open(n,true),made)
}

items_from(f,&made)
{
	new line[256],name[33],about[128],bool:here
	if(!f)
		return

	while(ini_line(f,line,charsmax(line)))
	{
		if(line[0] == '[')
		{
			here = bool:equali(line,"[items]")
			continue
		}
		new at = contain(line,"=")
		if(!here || at < 1)
			continue
		copy(name,min(32,at),line)
		copy(about,charsmax(about),line[at + 1])
		trim(name)
		trim(about)
		if(ARP_ItemByKey(name) > 0)
			log_amx("[ARP] crafting: [items]: there is an item ^"%s^" already",name)
		else if(++made <= 64)
			ARP_RegisterItem(name,"_Material",about,0)
	}
	fclose(f)
}

// The section [materials]: "metal = Scrap Metal 0, Steel Plate 2": a group that recipes ask for by its name, and how good each thing of it is
materials_read()
{
	g_Wants = 0
	g_Mats = 0
	for(new n;n <= g_Kinds;n++)
		materials_from(ini_open(n))
}

materials_from(f)
{
	new line[256],key[33],value[200],part[64],bool:here
	if(!f)
		return

	while(ini_line(f,line,charsmax(line)))
	{
		if(line[0] == '[')
		{
			here = bool:equali(line,"[materials]")
			continue
		}
		if(!here || !ini_split(line,key,charsmax(key),value,charsmax(value)))
			continue
		if(g_Wants >= WANTS)
		{
			log_amx("[ARP] crafting: more than %d groups and grades: %s is left out",WANTS,key)
			continue
		}

		// its members are read before it has its place: they may be gear, which takes places too
		new list[MEMBERS],n
		g_Bad[0] = 0
		while(value[0] && n < MEMBERS)
		{
			strtok(value,part,charsmax(part),value,charsmax(value),',',0)
			trim(part)
			trim(value)

			new at = strlen(part) - 1,Float:good = -1.0,kind,num
			while(at > 0 && (isdigit(part[at]) || part[at] == '.'))
				at--
			if(at > 0 && part[at + 1] && part[at] == ' ')
			{
				good = floatclamp(str_to_float(part[at + 1]),0.0,4.0)
				part[at] = 0
			}
			if(!part_read(part,kind,num,true))
			{
				log_amx("[ARP] crafting: [materials] %s: %s",key,g_Bad)
				g_Bad[0] = 0
				continue
			}
			list[n++] = kind
			if(good >= 0.0 && kind > 0 && g_Mats < MATERIALS)
			{
				g_MatK[g_Mats] = kind
				g_MatQ[g_Mats++] = good
			}
		}
		if(!n || g_Wants >= WANTS)
			continue
		new w = g_Wants++
		copy(g_WName[w],charsmax(g_WName[]),key)
		formatex(g_WText[w],charsmax(g_WText[]),"%s (any)",key)
		ucfirst(g_WText[w])
		g_WGear[w] = 0
		g_WItems[w] = n
		for(new i;i < n;i++)
			g_WItem[w][i] = list[i]
	}
	fclose(f)
}

// What msscript says of a script: 0 it has no grades or there is no msscript, 1 it has grades and a condition, 2 grades alone
gear_known(const script[])
{
	if(!p_Gear)
		p_Gear = get_cvar_pointer("msscript_gear_got")
	if(!p_Gear || contain(script,"^"") >= 0 || contain(script,";") >= 0)
		return 0
	set_pcvar_string(p_Gear,"")
	server_cmd("msscript_gear_make ^"%s^"",script)
	server_exec()

	return clamp(get_pcvar_num(p_Gear),0,2)
}

// gear of a script from a grade up (0 any, 1 Worn .. 5 Singular) as something to ask for: its number under 0, 0 when there is none
want_gear(const script[],grade)
{
	for(new w;w < g_Wants;w++)
		if(g_WGear[w] == grade + 1 && equali(g_WName[w],script))
			return -1 - w

	if(g_Wants >= WANTS)
	{
		bad("more than %d groups and grades",WANTS)
		return 0
	}
	new key[40],name[33],kind
	if(gear_known(script))
	{
		formatex(key,charsmax(key),"%s#0",script)
		kind = ARP_ItemByKey(key)
	}
	if(kind < 1)
	{
		bad("no gear ^"%s^" that has grades (the adventure's guns, armour and implants; it needs msscript)",script)
		return 0
	}
	ARP_GetItemName(kind,name,32)
	new w = g_Wants++
	copy(g_WName[w],charsmax(g_WName[]),script)
	g_WGear[w] = grade + 1
	g_WItems[w] = 0
	if(grade < 2)
		formatex(g_WText[w],charsmax(g_WText[]),"%s (any)",name)
	else
		formatex(g_WText[w],charsmax(g_WText[]),"%s %s%s",g_Grades[grade - 1],name,grade < 5 ? "+" : "")

	return -1 - w
}

part_name(part,out[],len)
{
	out[0] = 0
	if(part < 0)
		copy(out,len,g_WText[-1 - part])
	else if(part > 0)
	{
		new name[33]
		ARP_GetItemName(part,name,32)
		copy(out,len,name)
	}
}

// A gear item's key apart ("gun_m60#8f3a21bc-35"): its script, its grade (0 Worn .. 4, -1 a plain copy), its condition in percent, what is mounted. False: no gear
bool:gear_read(kind,script[33],&grade,&cond,&mount)
{
	new key[40]
	if(kind > 0)
		ARP_GetItemKey(kind,key,32)
	new at = contain(key,"#")
	if(at < 1)
		return false

	copy(script,min(32,at),key)
	new roll,worn,bool:after
	for(new i = at + 1;key[i];i++)
	{
		if(key[i] == '-')
		{
			after = true
			continue
		}
		new c = isdigit(key[i]) ? key[i] - '0' : (key[i] | 32) - 'a' + 10
		if(after)
			worn = worn << 4 | c
		else
			roll = roll << 4 | c
	}
	grade = roll ? min(roll & 7,4) : -1
	cond = (15 - (worn >> 4 & 15)) * 100 / 15
	mount = worn & 15

	return true
}

// Whether a thing is what a recipe asks for
bool:is_it(part,kind)
{
	if(kind < 1 || part >= 0)
		return kind > 0 && part == kind

	new w = -1 - part
	if(g_WGear[w])
	{
		new script[33],grade,cond,mount
		return gear_read(kind,script,grade,cond,mount) && equali(script,g_WName[w]) && grade + 2 >= g_WGear[w]
	}
	for(new i;i < g_WItems[w];i++)
		if(is_it(g_WItem[w][i],kind))
			return true

	return false
}

// how good a thing is, on the scale of the grades; -1.0: that is not said of it
Float:quality(kind)
{
	new script[33],grade,cond,mount
	if(gear_read(kind,script,grade,cond,mount) && (grade >= 0 || gear_rolled(script)))
		return grade < 0 ? 1.0 : float(grade)
	for(new i;i < g_Mats;i++)
		if(g_MatK[i] == kind)
			return g_MatQ[i]

	return -1.0
}

// a plain copy of a script that recipes know with grades
bool:gear_rolled(const script[])
{
	for(new w;w < g_Wants;w++)
		if(g_WGear[w] && equali(g_WName[w],script))
			return true

	return false
}

bad(const fmt[],any:...)
	if(!g_Bad[0])
		vformat(g_Bad,charsmax(g_Bad),fmt,2)

// "Scrap Metal x4": the item and how many. False: no such item here. With wants also a group ("metal x4") or gear by its grade ("gun_ak47#any", "gun_ak47#fine")
bool:part_read(const text[],&kind,&num,bool:wants = false)
{
	new name[64]
	copy(name,charsmax(name),text)
	trim(name)
	num = 1

	new len = strlen(name),at = len - 1
	while(at > 0 && isdigit(name[at]))
		at--
	if(at > 0 && at < len - 1 && (name[at] == 'x' || name[at] == 'X') && name[at - 1] == ' ')
	{
		num = str_to_num(name[at + 1])
		name[at - 1] = 0
		trim(name)
	}

	if(num < 1 || num > 999)
	{
		bad("%s: a count is 1 to 999",text)
		return false
	}

	new mark = contain(name,"#")
	if(wants && mark > 0)
		for(new g = -1;g < sizeof g_Grades;g++)
			if(equali(name[mark + 1],g < 0 ? "any" : g_Grades[g]))
			{
				name[mark] = 0
				kind = want_gear(name,g + 1)

				return kind != 0
			}
	if(wants)
		for(new w;w < g_Wants;w++)
			if(!g_WGear[w] && equali(g_WName[w],name))
			{
				kind = -1 - w
				return true
			}

	kind = ARP_ItemByKey(name)
	if(kind < 1)
	{
		bad("there is no item ^"%s^" on this server",name)
		return false
	}

	return true
}

// one more of a list; the same item twice is one entry
list_add(list[],nums[],&count,most,kind,num,const what[])
{
	for(new i;i < count;i++)
		if(list[i] == kind)
		{
			nums[i] += num
			return
		}
	if(count >= most)
	{
		bad("more than %d different things of ^"%s^"",most,what)
		return
	}
	list[count] = kind
	nums[count++] = num
}

recipe_clear(r)
{
	g_RName[r][0] = 0
	g_RIns[r] = 0
	g_RKeeps[r] = 0
	g_RPat[r] = false
	g_ROuts[r] = 0
	g_RFails[r] = 0
	g_REfs[r] = 0
	g_REvent[r][0] = 0
	g_RShow[r][0] = 0
	g_RSecs[r] = 3
	g_RChance[r] = 100
	g_RSkill[r] = 0
	g_RXp[r] = 0
	g_RPrice[r] = 0
	g_RSet[r] = -1
	copy(g_RBench[r],charsmax(g_RBench[]),g_KWord[g_Of])
	g_RWhere[r] = 1 << g_Of
	g_RGear[r][0] = 0
	g_RGrade[r] = 0.0
	g_RBest[r] = -1
	g_Bad[0] = 0
	g_Syms = 0
	g_RowsN = 0
}

effect_read(r,const value[])
{
	new word[16],rest[40]
	strtok(value,word,charsmax(word),rest,charsmax(rest),' ',1)
	trim(rest)
	if(g_REfs[r] >= EFFECTS)
	{
		bad("more than %d effects",EFFECTS)
		return
	}
	for(new e;e < sizeof g_EfWord;e++)
	{
		if(!equali(word,g_EfWord[e]))
			continue
		new n = str_to_num(rest)
		if(e == EF_EVENT ? !rest[0] : (n < 1 || n > 1000000))
		{
			bad("effect = %s: it needs a %s after it",word,e == EF_EVENT ? "name" : "number")
			return
		}
		if(e == EF_EVENT)
			copy(g_REvent[r],charsmax(g_REvent[]),rest)
		g_REf[r][g_REfs[r]] = e
		g_REfN[r][g_REfs[r]++] = n
		return
	}
	bad("there is no effect ^"%s^": heal, armor, hunger, thirst, credits, xp or event",word)
}

// "R.R" / ".S." / "..."
pattern_read(const value[])
{
	new at
	g_RowsN = 0
	while(value[at])
	{
		if(value[at++] != '"')
			continue
		if(g_RowsN >= 3)
		{
			bad("a pattern has at most three rows")
			return
		}
		new n
		while(value[at] && value[at] != '"')
		{
			if(n >= 3)
			{
				bad("a row of a pattern has at most three letters")
				return
			}
			g_Rows[g_RowsN][n++] = value[at++]
		}
		while(n < 4)
			g_Rows[g_RowsN][n++] = 0
		g_RowsN++
		if(value[at])
			at++
	}
	if(!g_RowsN)
		bad("a pattern is written ^"AB.^" / ^".A.^"")
}

pattern_done(r)
{
	new cell[TILES],left = 3,top = 3
	for(new y;y < g_RowsN;y++)
		for(new x;x < 3 && g_Rows[y][x];x++)
			if(g_Rows[y][x] != '.' && g_Rows[y][x] != ' ')
			{
				cell[y * 3 + x] = g_Rows[y][x]
				left = min(left,x)
				top = min(top,y)
			}
	if(top > 2)
	{
		bad("the pattern is empty")
		return
	}

	for(new i;i < TILES;i++)
	{
		g_RPatK[r][i] = 0
		g_RPatN[r][i] = 0
	}
	for(new i;i < TILES;i++)
	{
		if(!cell[i])
			continue
		new s = -1
		for(new k;k < g_Syms;k++)
			if(g_SymC[k] == cell[i])
				s = k
		if(s < 0)
		{
			bad("the pattern has a %c and no line says what it is",cell[i])
			return
		}
		new to = (i / 3 - top) * 3 + i % 3 - left
		g_RPatK[r][to] = g_SymK[s]
		g_RPatN[r][to] = g_SymN[s]
		list_add(g_RIn[r],g_RInN[r],g_RIns[r],PARTS,g_SymK[s],g_SymN[s],"in")
	}
	g_RPat[r] = true
	for(new i;i < g_RKeeps[r];i++)
		for(new k;k < g_RIns[r];k++)
			if(g_RKeep[r][i] == g_RIn[r][k])
				bad("with a pattern, what is kept cannot also be used up")
}

// The recipe is complete: 1 when nothing is wrong with it
recipe_done(r)
{
	if(g_RowsN && !g_Bad[0])
	{
		if(g_RIns[r])
			bad("it has a pattern and ^"in^" lines: one or the other")
		else
			pattern_done(r)
	}
	if(g_RGear[r][0])
	{
		// its plain item is the first of what comes out: the picture and the name in the window, and the room it takes
		new known = gear_known(g_RGear[r]),key[40],kind
		formatex(key,charsmax(key),"%s#0",g_RGear[r])
		if(known)
			kind = ARP_ItemByKey(key)
		if(kind < 1)
			bad("gear = %s: there is no such gun, armour or implant (it needs msscript)",g_RGear[r])
		else if(g_ROuts[r] >= OUTS)
			bad("more than %d different things of ^"out^"",OUTS)
		else
		{
			for(new i = g_ROuts[r]++;i > 0;i--)
			{
				g_ROut[r][i] = g_ROut[r][i - 1]
				g_ROutN[r][i] = g_ROutN[r][i - 1]
			}
			g_ROut[r][0] = kind
			g_ROutN[r][0] = 1
		}
		g_RWear[r] = known == 1
	}
	if(!g_RIns[r])
		bad("nothing goes in")
	if(!g_ROuts[r] && !g_REfs[r])
		bad("nothing comes out: it needs an ^"out^" or an ^"effect^"")
	if(g_RIns[r] + g_RKeeps[r] > TILES)
		bad("more different things than there are tiles")

	if(g_Bad[0])
	{
		log_amx("[ARP] crafting: [%s] is left out: %s",g_RName[r],g_Bad)
		return 0
	}

	new len
	for(new i;i < g_REfs[r];i++)
		if(g_REf[r][i] != EF_EVENT)
		{
			len += formatex(g_RShow[r][len],charsmax(g_RShow[]) - len,"%s",len ? ", " : "")
			len += formatex(g_RShow[r][len],charsmax(g_RShow[]) - len,g_EfShow[g_REf[r][i]],g_REfN[r][i])
		}

	return 1
}

recipes_read()
{
	g_Recipes = 0
	materials_read()
	for(new n;n <= g_Kinds;n++)
	{
		// a recipe without a line "bench" belongs to the bench whose file it is in
		g_Of = max(n - 1,0)
		recipes_from(ini_open(n))
	}
	log_amx("[ARP] crafting: %d recipes",g_Recipes)
	files_tell()

	return g_Recipes
}

recipes_from(f)
{
	new line[256],key[24],value[200],bool:here,kind,num,r
	if(!f)
		return

	while(ini_line(f,line,charsmax(line)))
	{
		if(!line[0])
			continue
		if(line[0] == '[')
		{
			if(here)
				g_Recipes += recipe_done(g_Recipes)
			here = false

			new end = contain(line,"]")
			if(end > 0)
				line[end] = 0
			trim(line[1])
			if(equali(line[1],"sounds") || equali(line[1],"items") || equali(line[1],"benches") || equali(line[1],"materials") || !line[1])
				continue
			if(g_Recipes >= RECIPES)
			{
				log_amx("[ARP] crafting: more than %d recipes: the rest is left out",RECIPES)
				break
			}
			r = g_Recipes
			recipe_clear(r)
			copy(g_RName[r],charsmax(g_RName[]),line[1])
			here = true
			continue
		}
		if(!here)
			continue
		if(!ini_split(line,key,charsmax(key),value,charsmax(value)))
		{
			bad("^"%s^" is no line of a recipe",line)
			continue
		}

		num = str_to_num(value)
		if(equal(key,"in"))
		{
			if(part_read(value,kind,num,true))
				list_add(g_RIn[r],g_RInN[r],g_RIns[r],PARTS,kind,num,key)
		}
		else if(equal(key,"keep"))
		{
			if(part_read(value,kind,num,true))
				list_add(g_RKeep[r],g_RKeepN[r],g_RKeeps[r],PARTS,kind,num,key)
		}
		else if(equal(key,"out"))
		{
			if(part_read(value,kind,num))
				list_add(g_ROut[r],g_ROutN[r],g_ROuts[r],OUTS,kind,num,key)
		}
		else if(equal(key,"gear"))
			copy(g_RGear[r],charsmax(g_RGear[]),value)
		else if(equal(key,"grade"))
			g_RGrade[r] = floatclamp(str_to_float(value),-4.0,4.0)
		else if(equal(key,"best"))
		{
			for(new g;g < sizeof g_Grades;g++)
				if(equali(value,g_Grades[g]))
					g_RBest[r] = g
			if(g_RBest[r] < 0)
				bad("best = %s: Worn, Sound, Fine, Prized or Singular",value)
		}
		else if(equal(key,"fail"))
		{
			if(part_read(value,kind,num))
				list_add(g_RFail[r],g_RFailN[r],g_RFails[r],OUTS,kind,num,key)
		}
		else if(equal(key,"effect"))
			effect_read(r,value)
		else if(equal(key,"pattern"))
			pattern_read(value)
		else if(equal(key,"time"))
			g_RSecs[r] = clamp(num,1,600)
		else if(equal(key,"chance"))
			g_RChance[r] = clamp(num,1,100)
		else if(equal(key,"skill"))
			g_RSkill[r] = clamp(num,0,100)
		else if(equal(key,"xp"))
			g_RXp[r] = clamp(num,0,100000)
		else if(equal(key,"price"))
			g_RPrice[r] = clamp(num,0,100000000)
		else if(equal(key,"bench"))
			where_read(r,value)
		else if(equal(key,"sounds"))
		{
			for(new s;s < g_Sets;s++)
				if(equali(g_SName[s],value))
					g_RSet[r] = s
			if(g_RSet[r] < 0)
				log_amx("[ARP] crafting: [%s] is silent: there are no sounds ^"%s^" (a new set is heard after a map change)",g_RName[r],value)
		}
		else if(!key[1])
		{
			// a letter of the pattern, in the case it is written in
			if(g_Syms < TILES && part_read(value,kind,num,true))
			{
				g_SymC[g_Syms] = line[0]
				g_SymK[g_Syms] = kind
				g_SymN[g_Syms++] = num
			}
		}
		else
			bad("it does not know ^"%s^"",key)
	}
	if(here && g_Recipes < RECIPES)
		g_Recipes += recipe_done(g_Recipes)
	fclose(f)
}

public CmdReload()
{
	// who is at a bench has the numbers of recipes that may be others now
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_At[id])
		{
			leave(id,0)
			ARP_ClientPrint(id,"The recipes have changed. Open the bench again.")
		}
	server_print("[ARP] crafting: %d recipes",recipes_read())

	return PLUGIN_HANDLED
}

public CmdRecipes()
{
	new name[33]
	for(new r;r < g_Recipes;r++)
	{
		server_print("%2d  %s  (%d s, %d percent, level %d, %d xp, price %d, bench %s%s)",r + 1,g_RName[r],g_RSecs[r],g_RChance[r],g_RSkill[r],g_RXp[r],g_RPrice[r],g_RBench[r],g_RPat[r] ? ", pattern" : "")
		for(new i;i < g_RIns[r];i++)
		{
			part_name(g_RIn[r][i],name,32)
			server_print("      in    %d %s",g_RInN[r][i],name)
		}
		for(new i;i < g_RKeeps[r];i++)
		{
			part_name(g_RKeep[r][i],name,32)
			server_print("      keep  %d %s",g_RKeepN[r][i],name)
		}
		for(new i;i < g_ROuts[r];i++)
		{
			ARP_GetItemName(g_ROut[r][i],name,32)
			server_print("      %s %d %s",!i && g_RGear[r][0] ? "gear " : "out  ",g_ROutN[r][i],name)
		}
		if(g_RShow[r][0] || g_REvent[r][0])
			server_print("      does  %s%s%s",g_RShow[r],g_REvent[r][0] ? " event " : "",g_REvent[r])
	}

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- the skill (msscript)

// gives him xp first; then g_Level and g_Pct are what he has. Level -1: there is no such skill here
skill(id,xp = 0)
{
	g_Level[id] = -1
	g_Pct[id] = 0
	if(!p_Got)
		p_Got = get_cvar_pointer("msscript_skill_got")
	if(!p_Got || is_user_bot(id))
		return

	set_pcvar_num(p_Got,-9)
	server_cmd("msscript_craft %d %d",id,xp)
	server_exec()
	new got = get_pcvar_num(p_Got)
	if(got < 0)
		return

	g_Level[id] = got / 1000
	g_Pct[id] = min(got % 1000,99)
}

bool:skilled(id,r)
	return g_Level[id] < 0 || g_Level[id] >= g_RSkill[r]

chance(id,r)
	return g_Level[id] <= g_RSkill[r] ? g_RChance[r] : clamp(g_RChance[r] + (g_Level[id] - g_RSkill[r]) * get_pcvar_num(p_Bonus),1,100)

// ---------------------------------------------------------------------------------------------------------------------- what the tiles make

on_tiles(id,part)
{
	new n
	for(new t;t < TILES;t++)
		if(is_it(part,g_TK[id][t]))
			n += g_TN[id][t]

	return n
}

need_of(const list[],const nums[],count,kind)
{
	for(new i;i < count;i++)
		if(list[i] == kind || is_it(list[i],kind))
			return nums[i]

	return 0
}

// the kinds he has, each once; read once a frame
new g_Mine[96]
new g_Mines
new g_MineOf
new Float:g_MineAt

mine(id)
{
	if(g_MineOf == id && g_MineAt == get_gametime())
		return

	g_MineOf = id
	g_MineAt = get_gametime()
	g_Mines = 0
	for(new cell;cell < 240 && g_Mines < sizeof g_Mine;cell++)
	{
		new kind = ARP_CraftCell(id,cell),i
		while(i < g_Mines && g_Mine[i] != kind)
			i++
		if(kind > 0 && i == g_Mines)
			g_Mine[g_Mines++] = kind
	}
}

// all he has of what a recipe asks for, on the bench or not
have(id,part)
{
	if(part >= 0)
		return ARP_CraftFree(id,part) + ARP_CraftHeld(id,part)

	new n
	mine(id)
	for(new i;i < g_Mines;i++)
		if(is_it(part,g_Mine[i]))
			n += ARP_CraftFree(id,g_Mine[i]) + ARP_CraftHeld(id,g_Mine[i])

	return n
}

in_of(r,kind)
	return need_of(g_RIn[r],g_RInN[r],g_RIns[r],kind)

keep_of(r,kind)
	return need_of(g_RKeep[r],g_RKeepN[r],g_RKeeps[r],kind)

// where the pattern begins on his tiles: what is kept lies anywhere, the rest is the pattern. False: nothing else lies there
bool:corner(id,r,&left,&top)
{
	left = 3
	top = 3
	for(new t;t < TILES;t++)
		if(g_TK[id][t] && !keep_of(r,g_TK[id][t]))
		{
			left = min(left,t % 3)
			top = min(top,t / 3)
		}

	return top < 3
}

// What a recipe asks for is served in this order, so that a thing which is more than one of its parts ("Steel Plate" and "any metal") goes to the part that takes nothing
// else first: 0 one item, 1 gear from a grade up, 2 gear of any grade, 3 a group
rank(part)
{
	if(part >= 0)
		return 0

	new gear = g_WGear[-1 - part]

	return gear > 1 ? 1 : gear ? 2 : 3
}

// g_Use: how many leave each tile for so many times of a recipe without a pattern. False: the tiles do not hold that. No thing is counted for two parts
bool:serve(id,r,times)
{
	new kept[TILES]
	for(new t;t < TILES;t++)
		g_Use[t] = 0
	for(new i;i < g_RKeeps[r];i++)
		for(new t,rest = g_RKeepN[r][i];t < TILES && rest > 0;t++)
			if(g_TN[id][t] > kept[t] && is_it(g_RKeep[r][i],g_TK[id][t]))
			{
				new n = min(rest,g_TN[id][t] - kept[t])
				kept[t] += n
				rest -= n
			}

	for(new pass;pass < 4;pass++)
		for(new i;i < g_RIns[r];i++)
		{
			if(rank(g_RIn[r][i]) != pass)
				continue
			new rest = g_RInN[r][i] * times
			for(new t = TILES - 1;t >= 0 && rest > 0;t--)
				if(g_TN[id][t] > g_Use[t] + kept[t] && is_it(g_RIn[r][i],g_TK[id][t]))
				{
					new n = min(rest,g_TN[id][t] - g_Use[t] - kept[t])
					g_Use[t] += n
					rest -= n
				}
			if(rest > 0)
				return false
		}

	return true
}

// how often the tiles are enough for a recipe; 0: they are not it
matches(id,r)
{
	new times = 9999
	if(g_RPat[r])
	{
		new left,top
		if(!corner(id,r,left,top))
			return 0
		for(new y;y < 3;y++)
			for(new x;x < 3;x++)
			{
				new kind,num,p = y * 3 + x
				if(y + top < 3 && x + left < 3)
				{
					new t = (y + top) * 3 + x + left
					if(!keep_of(r,g_TK[id][t]))
					{
						kind = g_TK[id][t]
						num = g_TN[id][t]
					}
				}
				if(kind ? !is_it(g_RPatK[r][p],kind) : g_RPatK[r][p] != 0)
					return 0
				if(kind)
					times = min(times,num / g_RPatN[r][p])
			}
	}
	else
	{
		for(new t;t < TILES;t++)
			if(g_TK[id][t] && !in_of(r,g_TK[id][t]) && !keep_of(r,g_TK[id][t]))
				return 0
		for(new i;i < g_RIns[r];i++)
			times = min(times,on_tiles(id,g_RIn[r][i]) / g_RInN[r][i])
		// that is the most it can be; the most that is there when each thing counts once
		new low
		while(low < times)
		{
			new mid = (low + times + 1) / 2
			if(serve(id,r,mid))
				low = mid
			else
				times = mid - 1
		}
	}
	for(new i;i < g_RKeeps[r];i++)
		if(on_tiles(id,g_RKeep[r][i]) < g_RKeepN[r][i])
			return 0

	return times
}

bool:made_here(r,b)
	return bool:(g_RWhere[r] >> g_BK[b] & 1)

// the recipe the tiles are: the one he clicked when they are that, else one with a pattern, else the one that uses up the most
look(id)
{
	new best = -1,most = -1,b = g_At[id] - 1
	if(g_Pick[id] >= 0 && matches(id,g_Pick[id]))
		best = g_Pick[id]
	else
	{
		for(new r;r < g_Recipes;r++)
		{
			if(!made_here(r,b) || !matches(id,r))
				continue
			new weight = g_RPat[r] ? 100000 : 0
			for(new i;i < g_RIns[r];i++)
				weight += g_RInN[r][i]
			if(weight > most)
			{
				most = weight
				best = r
			}
		}
		// clicked, and something is missing: the window says what
		if(best < 0)
			best = g_Pick[id]
	}
	g_Times[id] = best >= 0 ? matches(id,best) : 0
	g_Makes[id] = best
	g_Tell[id] |= TELL_GRID | TELL_RESULT
}

// "2 Scrap Metal, 1 Rope": what he has too little of for one. How many different things that are
missing(id,r,out[],len)
{
	new name[33],at,short_,list[PARTS * 2],nums[PARTS * 2],n
	for(new i;i < g_RIns[r];i++)
		list_add(list,nums,n,PARTS * 2,g_RIn[r][i],g_RInN[r][i],"")
	for(new i;i < g_RKeeps[r];i++)
		list_add(list,nums,n,PARTS * 2,g_RKeep[r][i],g_RKeepN[r][i],"")

	out[0] = 0
	for(new i;i < n;i++)
	{
		new less = nums[i] - have(id,list[i])
		// what another part of it needs by its name is not there for the group
		for(new k;k < n && rank(list[i]);k++)
			if(list[k] > 0 && is_it(list[i],list[k]))
				less += min(have(id,list[k]),nums[k])
		if(less < 1)
			continue
		part_name(list[i],name,32)
		at += formatex(out[at],len - at,"%s%d %s",at ? ", " : "",less,name)
		short_++
	}

	return short_
}

// g_Use: how many leave each tile for one time of the recipe
plan(id,r)
{
	for(new t;t < TILES;t++)
		g_Use[t] = 0
	if(g_RPat[r])
	{
		new left,top
		if(corner(id,r,left,top))
			for(new p;p < TILES;p++)
				if(g_RPatK[r][p])
					g_Use[(p / 3 + top) * 3 + p % 3 + left] = g_RPatN[r][p]
		return
	}

	serve(id,r,1)
}

// How good one time of it comes out. Where gear goes in, its grades and its condition say it; else the quality of the materials that have one. His skill lifts it
judge(id,r)
{
	new Float:gear,Float:stuff,gears,stuffs,conds,best = -1,script[33],grade,cond,mount
	plan(id,r)
	g_JMount = 0
	for(new t;t < TILES;t++)
	{
		new Float:good = g_Use[t] ? quality(g_TK[id][t]) : -1.0
		if(good < 0.0)
			continue
		if(gear_read(g_TK[id][t],script,grade,cond,mount))
		{
			gear += good * float(g_Use[t])
			conds += cond * g_Use[t]
			gears += g_Use[t]
			best = max(best,grade)
			if(equali(script,g_RGear[r]))
				g_JMount |= mount
		}
		else
		{
			stuff += good * float(g_Use[t])
			stuffs += g_Use[t]
		}
	}

	new over = max(g_Level[id] - g_RSkill[r],0),Float:base = gears ? gear / float(gears) : stuffs ? stuff / float(stuffs) : -1.0
	// good materials help a rebuilt gun a little
	if(gears && stuffs)
		base += 0.15 * stuff / float(stuffs)
	g_JPower = base < 0.0 ? 1.0 : 0.75 + 0.25 * base
	base = floatmax(base,0.0)
	best = max(best,g_RBest[r] >= 0 ? g_RBest[r] : get_pcvar_num(p_Best))
	g_JGrade = floatclamp(base + g_RGrade[r] + floatmin(float(over * get_pcvar_num(p_Lift)) / 100.0,1.0),0.0,float(clamp(best,0,4)))
	g_JCond = clamp((gears ? conds / gears + 15 : 70 + floatround(base * 8.0)) + over,10,100)
}

// "SOUND 40% / FINE 60%, CONDITION 85%", "HEALTH +20": what it will be
shown(id,r,out[],len)
{
	out[0] = 0
	if(g_Times[id] < 1)
	{
		// nothing is laid out yet: as the file has it
		copy(out,len,g_RGear[r][0] && !g_RShow[r][0] ? "BY MATERIALS" : g_RShow[r])
		return
	}

	new at
	judge(id,r)
	if(g_RGear[r][0])
	{
		new low = floatround(g_JGrade,floatround_floor),odds = floatround((g_JGrade - float(low)) * 100.0),word[2][12]
		copy(word[0],11,g_Grades[low])
		copy(word[1],11,g_Grades[min(low + 1,4)])
		strtoupper(word[0])
		strtoupper(word[1])
		if(odds < 1)
			at = copy(out,len,word[0])
		else if(odds > 99)
			at = copy(out,len,word[1])
		else
			at = formatex(out,len,"%s %d%% / %s %d%%",word[0],100 - odds,word[1],odds)
		if(g_RWear[r])
			at += formatex(out[at],len - at,", CONDITION %d%%",g_JCond)
	}
	for(new i;i < g_REfs[r];i++)
		if(g_REf[r][i] != EF_EVENT)
		{
			at += copy(out[at],len - at,at ? ", " : "")
			at += formatex(out[at],len - at,g_EfShow[g_REf[r][i]],strength(r,i))
		}
}

// an effect's number, by the quality of what went in (g_JPower); credits and xp are as written
strength(r,i)
	return g_REf[r][i] <= EF_THIRST ? max(floatround(float(g_REfN[r][i]) * g_JPower),1) : g_REfN[r][i]

// A copy of the recipe's gear, of the grade and condition that judge() said: its item, 0 when msscript does not answer
gear_make(id,r)
{
	new key[40],grade = floatround(g_JGrade,floatround_floor)
	if(random_float(0.0,1.0) < g_JGrade - float(grade))
		grade++
	if(!p_Gear)
		return 0

	set_pcvar_string(p_Gear,"")
	server_cmd("msscript_gear_make ^"%s^" %d %d %d %d",g_RGear[r],min(grade,4),clamp(random_num(0,70) + max(g_Level[id] - g_RSkill[r],0) * 3,0,100),g_JCond,g_JMount)
	server_exec()
	get_pcvar_string(p_Gear,key,charsmax(key))

	return contain(key,"#") > 0 ? ARP_ItemByKey(key) : 0
}

// the things for one time go, what it makes arrives (gear: that copy of it), or what a failed try leaves
swap(id,r,bool:good,bool:dry,gear = 0)
{
	new take[TILES],taken[TILES],n,give[OUTS]
	plan(id,r)
	for(new t;t < TILES;t++)
		if(g_Use[t])
			list_add(take,taken,n,TILES,g_TK[id][t],g_Use[t],"")
	if(!good)
		return ARP_CraftSwap(id,take,taken,n,g_RFail[r],g_RFailN[r],g_RFails[r],g_RPrice[r],dry)

	for(new i;i < g_ROuts[r];i++)
		give[i] = g_ROut[r][i]
	if(gear)
		give[0] = gear

	return ARP_CraftSwap(id,take,taken,n,give,g_ROutN[r],g_ROuts[r],g_RPrice[r],dry)
}

// why it cannot be made now, "" when it can
why_not(id,r,out[],len)
{
	out[0] = 0
	if(g_Times[id] < 1)
	{
		new need[NEED]
		if(missing(id,r,need,charsmax(need)))
			formatex(out,len,"MISSING: %s",need)
		else
			copy(out,len,"IT IS NOT LAID OUT")
	}
	else if(!skilled(id,r))
		formatex(out,len,"IT NEEDS CRAFTING %d",g_RSkill[r])
	else
		switch(swap(id,r,true,true))
		{
			case CRAFT_FULL: copy(out,len,"YOU HAVE NO ROOM FOR IT")
			case CRAFT_POOR: copy(out,len,"YOUR WALLET DOES NOT HOLD THE PRICE")
			case CRAFT_MISSING: copy(out,len,"THE THINGS ARE NOT THERE ANY MORE")
		}
}

// what one time uses up leaves the tiles
use_up(id,r)
{
	plan(id,r)
	for(new t;t < TILES;t++)
		if(g_Use[t])
			tile_less(id,t,g_Use[t])
	g_MineOf = 0
}

tile_less(id,t,n)
{
	n = min(n,g_TN[id][t])
	g_TN[id][t] -= n
	if(g_TN[id][t] < 1)
	{
		g_TK[id][t] = 0
		g_TN[id][t] = 0
	}

	return n
}

// ARP_Inventory knows what is held. Less than lies on the tiles (he used it, it was taken): the tiles are put right
agree(id)
{
	new bool:wrong
	for(new t = TILES - 1;t >= 0;t--)
	{
		new kind = g_TK[id][t]
		if(!kind)
			continue
		new over = on_tiles(id,kind) - ARP_CraftHeld(id,kind)
		if(over > 0)
		{
			tile_less(id,t,over)
			wrong = true
		}
	}
	if(!wrong)
		return

	look(id)
	if(g_Left[id])
		stop(id,"Something on the bench is gone.")
}

// ---------------------------------------------------------------------------------------------------------------------- at a bench

begin(id,b)
{
	if(g_At[id])
		leave(id,0)
	if(!LibraryExists("arp_inventory",LibType_Library))
		return
	if(g_BHp[b] <= 0.0)
	{
		ARP_ClientPrint(id,"This bench is out of order. It has to be repaired first.")
		return
	}
	if(g_Fixing[id])
		fix_stop(g_Fixing[id] - 1,"The repair stopped^nNothing was paid")

	new window = h9vgui_protocol(id) >= CRAFT_PROTOCOL && arpvgui_wanted(id)
	if(!ARP_CraftBegin(id,window))
		return

	g_At[id] = b + 1
	g_Win[id] = bool:window
	g_Pick[id] = -1
	g_Makes[id] = -1
	g_Times[id] = 0
	g_Left[id] = 0
	g_Seq[id] = 0
	g_Check[id] = 0.0
	for(new t;t < TILES;t++)
	{
		g_TK[id][t] = 0
		g_TN[id][t] = 0
	}
	skill(id)
	sort(id)

	if(window)
		flush(id)
	else
		menu_recipes(id,0)
}

// the bench's recipes: what he can make now first, then what lacks something, then what he is not skilled enough for; each in the order of the file
sort(id)
{
	new need[NEED]
	g_Orders[id] = 0
	for(new want = ST_READY;want <= ST_LEVEL;want++)
		for(new r;r < g_Recipes;r++)
			if(g_Orders[id] < SHOWN && made_here(r,g_At[id] - 1) && state_of(id,r,need,charsmax(need)) == want)
				g_Order[id][g_Orders[id]++] = r
}

state_of(id,r,need[],len)
{
	new n = missing(id,r,need,len)
	if(!skilled(id,r))
	{
		formatex(need,len,"NEEDS CRAFTING %d",g_RSkill[r])
		return ST_LEVEL
	}

	return n ? ST_MISSING : ST_READY
}

// he is done here. why: what his window is told, -1 nothing
leave(id,why)
{
	if(!g_At[id])
		return

	g_At[id] = 0
	g_Left[id] = 0
	for(new t;t < TILES;t++)
	{
		g_TK[id][t] = 0
		g_TN[id][t] = 0
	}
	ARP_CraftEnd(id)
	if(g_Win[id] && why >= 0 && is_user_connected(id))
	{
		msg(id,OP_CLOSE)
		write_byte(why)
		message_end()
	}
}

public ARP_CraftEnded(id,why)
{
	if(!g_At[id])
		return

	if(g_Left[id] && is_user_connected(id))
		ARP_ClientPrint(id,"You stopped crafting. Nothing was used up.")
	leave(id,why == CRAFT_END_SHUT ? -1 : 1)
}

public client_putinserver(id)
	forget(id)

public client_disconnect(id)
	forget(id)

forget(id)
{
	if(g_Fixing[id])
		fix_stop(g_Fixing[id] - 1,"")
	g_At[id] = 0
	g_Left[id] = 0
	g_Waiting[id] = ASK_NONE
	g_LookAt[id] = 0
	g_Look[id] = 0.0
}

// ---- the tiles

tiles_clear(id)
{
	for(new t;t < TILES;t++)
	{
		if(g_TK[id][t])
			ARP_CraftUnhold(id,g_TK[id][t],g_TN[id][t])
		g_TK[id][t] = 0
		g_TN[id][t] = 0
	}
}

tile_put(id,t,kind,num)
{
	new n = kind > 0 ? ARP_CraftHold(id,-1,kind,num) : 0
	if(n > 0)
	{
		g_TK[id][t] = kind
		g_TN[id][t] += n
	}

	return n
}

// which of his kinds is laid out for what a recipe asks: the poorest he has so many of, so that his best things are not used up by a click. 0: none
choose(id,part,num)
{
	if(part > 0)
		return part

	new best,Float:low,script[33],grade,cond,mount
	mine(id)
	for(new i;i < g_Mines;i++)
	{
		if(!is_it(part,g_Mine[i]) || ARP_CraftFree(id,g_Mine[i]) < num)
			continue
		new Float:good = quality(g_Mine[i]) * 1000.0
		if(gear_read(g_Mine[i],script,grade,cond,mount))
			good += float(cond)
		if(!best || good < low)
		{
			best = g_Mine[i]
			low = good
		}
	}

	return best
}

// what a recipe needs so many times is laid out, as far as he has it
lay(id,r,times)
{
	tiles_clear(id)
	if(g_RPat[r])
	{
		for(new t;t < TILES;t++)
			if(g_RPatK[r][t])
				tile_put(id,t,choose(id,g_RPatK[r][t],g_RPatN[r][t] * times),g_RPatN[r][t] * times)
	}
	else
		for(new pass,t;pass < 4;pass++)
			for(new i;i < g_RIns[r];i++)
				for(new rest = rank(g_RIn[r][i]) == pass ? g_RInN[r][i] * times : 0;rest > 0 && t < TILES;t++)
				{
					// a want may take several of his kinds, each on a tile of its own
					new n = tile_put(id,t,choose(id,g_RIn[r][i],1),rest)
					if(n < 1)
						break
					rest -= n
				}
	for(new i;i < g_RKeeps[r];i++)
		for(new t = TILES - 1;t >= 0;t--)
			if(!g_TK[id][t] && (!g_RPat[r] || !g_RPatK[r][t]))
			{
				tile_put(id,t,choose(id,g_RKeep[r][i],g_RKeepN[r][i]),g_RKeepN[r][i])
				break
			}
	g_Pick[id] = r
	look(id)
}

// it asks for items by their names alone: any of them is as good as the next
bool:plain(r)
{
	if(g_RGear[r][0])
		return false
	for(new i;i < g_RIns[r];i++)
		if(g_RIn[r][i] <= 0)
			return false

	return true
}

// how often he could make it with all he has
could(id,r)
{
	new times = 9999
	for(new i;i < g_RIns[r];i++)
		times = min(times,max(have(id,g_RIn[r][i]) - keep_of(r,g_RIn[r][i]),0) / g_RInN[r][i])

	return times
}

arg(const a[])
	return (!a[0] || strlen(a) > 6 || !is_str_num(a)) ? -1 : str_to_num(a)

// h9inv c ...: what his window says
public ARP_CraftCmd(id,const sub[],const a[],const b[],const c[])
{
	if(!g_At[id])
		return

	new x = arg(a),y = arg(b),z = arg(c)
	if(equal(sub,"close"))
	{
		if(g_Left[id])
			ARP_ClientPrint(id,"You stopped crafting. Nothing was used up.")
		leave(id,-1)
		return
	}
	if(equal(sub,"stop"))
	{
		if(g_Left[id])
			stop(id,"You stopped. Nothing was used up.")
		flush(id)
		return
	}
	if(g_Left[id])
	{
		ARP_CraftNote(id,1,"Stop the work first.")
		return
	}

	if(equal(sub,"put"))
		put(id,x,y,z)
	else if(equal(sub,"back") && x >= 0 && x < TILES && g_TK[id][x])
	{
		new kind = g_TK[id][x]
		ARP_CraftUnhold(id,kind,tile_less(id,x,y < 1 ? g_TN[id][x] : y))
		g_Pick[id] = -1
		look(id)
	}
	else if(equal(sub,"move") && x >= 0 && y >= 0 && x < TILES && y < TILES && x != y && g_TK[id][x])
	{
		new n = z < 1 ? g_TN[id][x] : min(z,g_TN[id][x]),kind = g_TK[id][x]
		if(!g_TK[id][y] || g_TK[id][y] == kind)
		{
			tile_less(id,x,n)
			g_TK[id][y] = kind
			g_TN[id][y] += n
		}
		else
		{
			n = g_TN[id][x]
			g_TK[id][x] = g_TK[id][y]
			g_TN[id][x] = g_TN[id][y]
			g_TK[id][y] = kind
			g_TN[id][y] = n
		}
		g_Pick[id] = -1
		look(id)
	}
	else if(equal(sub,"clear"))
	{
		tiles_clear(id)
		g_Pick[id] = -1
		look(id)
	}
	else if(equal(sub,"recipe") && x >= 0 && x < g_Orders[id])
	{
		// laid out for as often as he has the things for it: CRAFT ONE uses one part of it, CRAFT ALL all. Where what he lays out decides how good the result is, it is
		// laid out for one, and a click on the same one again is for one more
		new r = g_Order[id][x],times = plain(r) ? max(could(id,r),1) : g_Pick[id] == r ? g_Times[id] + 1 : 1
		if(plain(r))
			lay(id,r,times)
		else
		if(times > 1 && could(id,r) < times)
			ARP_CraftNote(id,1,"You do not have enough for one more.")
		else
			lay(id,r,times)
	}
	else if(equal(sub,"craft"))
		start(id,max(x,1))

	if(g_At[id])
	{
		g_Tell[id] |= TELL_LIST
		flush(id)
	}
}

put(id,cell,n,t)
{
	new kind = ARP_CraftCell(id,cell)
	if(!kind || n < 1)
		return

	if(t < 0 || t >= TILES)
	{
		t = -1
		for(new i;i < TILES && t < 0;i++)
			if(g_TK[id][i] == kind)
				t = i
		for(new i;i < TILES && t < 0;i++)
			if(!g_TK[id][i])
				t = i
	}
	if(t < 0 || (g_TK[id][t] && g_TK[id][t] != kind))
	{
		ARP_CraftNote(id,1,t < 0 ? "The bench is full." : "Something else lies there.")
		return
	}

	new held = ARP_CraftHold(id,cell,0,n)
	if(held < 1)
	{
		ARP_CraftNote(id,1,"That cannot go on the bench: you wear it or hold it, or it is bound to you.")
		return
	}
	g_TK[id][t] = kind
	g_TN[id][t] += held
	g_Pick[id] = -1
	look(id)
}

// ---------------------------------------------------------------------------------------------------------------------- the work

start(id,times)
{
	new why[NEED + 12]
	agree(id)
	new r = g_Makes[id]
	if(r < 0)
	{
		ARP_CraftNote(id,1,"These things make nothing together.")
		return 0
	}
	skill(id)
	why_not(id,r,why,charsmax(why))
	if(why[0])
	{
		g_Tell[id] |= TELL_RESULT
		ARP_CraftNote(id,1,why)
		return 0
	}

	g_Left[id] = min(times,g_Times[id])
	pev(id,pev_origin,g_Spot[id])
	pev(id,pev_health,g_Hp[id])
	g_Noise[id] = 0.0
	step(id)

	return 1
}

step(id)
{
	g_From[id] = get_gametime()
	g_To[id] = g_From[id] + float(g_RSecs[g_Makes[id]])
	g_Tell[id] |= TELL_WORK
}

stop(id,const why[])
{
	g_Left[id] = 0
	g_Tell[id] |= TELL_WORK | TELL_RESULT
	if(why[0])
		ARP_CraftNote(id,1,why)
	if(!g_Win[id])
		leave(id,-1)
}

noise(b,const sample[])
	if(sample[0] && b >= 0 && g_BEnt[b] && pev_valid(g_BEnt[b]))
		engfunc(EngFunc_EmitSound,g_BEnt[b],CHAN_ITEM,sample,0.7,ATTN_NORM,0,random_num(96,104))

// sparks from the bench's vice, for everybody who can see it; smoke: a failed try's
sparks(b,bool:smoke)
{
	if(b < 0 || !g_BEnt[b] || !pev_valid(g_BEnt[b]))
		return

	// the vice stands at the front on the left: 8 units before the middle, 19 to the side, 42 up (modelling\make-craftbench.mjs)
	new Float:at[3],Float:yaw = float(g_BYaw[b]),Float:c = floatcos(yaw,degrees),Float:n = floatsin(yaw,degrees)
	at[0] = g_BAt[b][0] + 8.0 * c + 19.0 * n
	at[1] = g_BAt[b][1] + 8.0 * n - 19.0 * c
	at[2] = g_BAt[b][2] + 43.0
	for(new i;i < (smoke ? 3 : 1);i++)
	{
		engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
		write_byte(TE_SPARKS)
		engfunc(EngFunc_WriteCoord,at[0])
		engfunc(EngFunc_WriteCoord,at[1])
		engfunc(EngFunc_WriteCoord,at[2])
		message_end()
	}
	if(!smoke || !g_Smoke)
		return
	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
	write_byte(TE_SMOKE)
	engfunc(EngFunc_WriteCoord,at[0])
	engfunc(EngFunc_WriteCoord,at[1])
	engfunc(EngFunc_WriteCoord,at[2])
	write_short(g_Smoke)
	write_byte(8)
	write_byte(12)
	message_end()
}

working(id,Float:now)
{
	new Float:at[3],Float:hp,s = g_RSet[g_Makes[id]]
	pev(id,pev_origin,at)
	pev(id,pev_health,hp)
	if(get_distance_f(at,g_Spot[id]) > 32.0)
		stop(id,"You moved away. Nothing was used up.")
	else if(pev(id,pev_button) & IN_ATTACK)
		stop(id,"You stopped. Nothing was used up.")
	else if(hp < g_Hp[id] - 0.5)
		stop(id,"You were hurt. Nothing was used up.")
	else if(now >= g_To[id])
		finish(id)
	else
	{
		g_Hp[id] = hp
		if(s >= 0 && g_SWorks[s] && now >= g_Noise[id])
		{
			noise(g_At[id] - 1,g_SWork[s][random_num(0,g_SWorks[s] - 1)])
			if(g_SSpark[s])
				sparks(g_At[id] - 1,false)
			g_Noise[id] = now + random_float(0.9,1.6)
		}
	}
}

finish(id)
{
	agree(id)
	if(!g_At[id] || !g_Left[id])
		return

	new r = g_Makes[id],s = g_RSet[r],bool:good = random_num(1,100) <= chance(id,r),gear
	judge(id,r)
	if(good && g_RGear[r][0])
	{
		gear = gear_make(id,r)
		if(gear < 1)
		{
			stop(id,"That cannot be made here now. Nothing was used up.")
			return
		}
	}
	new rc = swap(id,r,good,false,gear)

	// what a failed try leaves has no room: it leaves nothing
	if(rc == CRAFT_FULL && !good)
	{
		new fails = g_RFails[r]
		g_RFails[r] = 0
		rc = swap(id,r,false,false)
		g_RFails[r] = fails
	}
	if(rc != CRAFT_OK)
	{
		stop(id,rc == CRAFT_FULL ? "You have no room for it." : rc == CRAFT_POOR ? "Your wallet does not hold the price." : "Something on the bench is gone.")
		return
	}

	use_up(id,r)
	// the seconds at the bench are work: a job paid by work is paid for them, a failed try too (ARP_H9PiecePay, "craft")
	h9_piece_work(id,g_RSecs[r],"craft")
	if(s >= 0)
	{
		noise(g_At[id] - 1,good ? g_SDone[s] : g_SFail[s])
		if(!good && g_SSpark[s])
			sparks(g_At[id] - 1,true)
	}

	new name[33],auth[36],text[128],made[33]
	if(gear)
		ARP_GetItemName(gear,made,32)
	else
		copy(made,32,g_RName[r])
	get_user_name(id,name,32)
	get_user_authid(id,auth,35)
	ARP_Log("Crafting on %s: ^"%s<%s>^" %s ^"%s^"%s%s",g_Map,name,auth,good ? "made" : "failed at",g_RName[r],gear ? ": " : "",gear ? made : "")

	// a failure teaches a third
	new xp = good ? g_RXp[r] : g_RXp[r] / 3
	// what is far below him teaches him little
	if(xp > 0)
		xp = max(xp * max(100 - max(g_Level[id] - g_RSkill[r],0) * get_pcvar_num(p_Fade),10) / 100,1)
	for(new i;i < g_REfs[r] && good;i++)
	{
		new n = strength(r,i)
		switch(g_REf[r][i])
		{
			case EF_HEAL: gain(id,pev_health,n)
			case EF_ARMOR: gain(id,pev_armorvalue,n)
			case EF_HUNGER: ARP_SetUserHunger(id,max(ARP_GetUserHunger(id) - n,0))
			case EF_THIRST:
				if(runs("ARP_HungerMod.amxx") && callfunc_begin("H9Hunger_Drink","ARP_HungerMod.amxx") == 1)
				{
					callfunc_push_int(id)
					callfunc_push_int(n)
					callfunc_end()
				}
			case EF_CREDITS: ARP_SetUserWallet(id,ARP_GetUserWallet(id) + n)
			case EF_XP: xp += n
			case EF_EVENT: event(id,r)
		}
	}
	if(!g_At[id])
		return              // an event took him away

	new was = g_Level[id]
	skill(id,xp)
	g_Tell[id] |= TELL_SKILL | TELL_LIST
	formatex(text,charsmax(text),good ? "You made: %s." : "It did not work out: %s.",good ? made : g_RName[r])
	if(gear && g_RWear[r])
		formatex(text,charsmax(text),"You made: %s, condition %d%%.",made,g_JCond)
	if(was >= 0 && g_Level[id] > was)
		add(text,charsmax(text)," You craft better now.")
	ARP_CraftNote(id,good ? 0 : 1,text)

	g_Left[id]--
	pev(id,pev_health,g_Hp[id])
	g_Pick[id] = r
	look(id)
	if(g_Left[id] > 0)
	{
		new why[NEED + 12]
		why_not(id,r,why,charsmax(why))
		if(g_Makes[id] != r || why[0])
			stop(id,why)
		else
			step(id)
		return
	}
	g_Tell[id] |= TELL_WORK
	if(!g_Win[id])
		leave(id,-1)
}

event(id,r)
{
	static fwd
	new none
	if(!fwd)
		fwd = CreateMultiForward("ARP_H9Crafted",ET_IGNORE,FP_CELL,FP_STRING,FP_STRING,FP_CELL)
	ExecuteForward(fwd,none,id,g_RName[r],g_REvent[r],g_Level[id])
}

// health and armor up to a hundred, or to the health he may have
gain(id,what,n)
{
	new Float:now,Float:most = 100.0
	pev(id,what,now)
	if(what == pev_health)
	{
		pev(id,pev_max_health,most)
		most = floatmax(most,100.0)
	}
	if(now < most)
		set_pev(id,what,floatmin(now + float(n),most))
}

// ---------------------------------------------------------------------------------------------------------------------- what the window is told

msg(id,op)
{
	engfunc(EngFunc_MessageBegin,MSG_ONE,g_Msg,Float:{0.0,0.0,0.0},id)
	write_byte(op)
}

flush(id)
{
	if(!g_At[id] || !g_Win[id])
		return

	// a header of the inventory's empties what his window knows: everything again
	new seq = ARP_CraftShown(id)
	if(!seq)
		return
	if(seq != g_Seq[id])
	{
		g_Seq[id] = seq
		g_Tell[id] = TELL_OPEN | TELL_GRID | TELL_RESULT | TELL_WORK | TELL_LIST
		for(new i;i < RECIPES;i++)
			g_Told[id][i] = -1
	}

	if(g_Tell[id] & TELL_OPEN)
	{
		if(!ARP_CraftBudget(id))
			return
		msg(id,OP_OPEN)
		write_byte(0)
		write_short(g_Level[id])
		write_byte(g_Pct[id])
		write_byte(g_Orders[id])
		write_string(g_KName[g_BK[g_At[id] - 1]])
		message_end()
		g_Tell[id] &= ~(TELL_OPEN | TELL_SKILL)
	}

	if(g_Tell[id] & TELL_SKILL)
	{
		if(!ARP_CraftBudget(id))
			return
		msg(id,OP_SKILL)
		write_short(g_Level[id])
		write_byte(g_Pct[id])
		message_end()
		g_Tell[id] &= ~TELL_SKILL
	}

	if(g_Tell[id] & (TELL_GRID | TELL_RESULT))
	{
		new kinds[TILES + 1],n,r = g_Makes[id]
		for(new t;t < TILES;t++)
			if(g_TK[id][t])
				kinds[n++] = g_TK[id][t]
		if(r >= 0 && g_ROuts[r])
			kinds[n++] = g_ROut[r][0]
		if(n && !ARP_CraftKinds(id,kinds,n))
			return
	}

	if(g_Tell[id] & TELL_GRID)
	{
		if(!ARP_CraftBudget(id))
			return
		msg(id,OP_GRID)
		for(new t;t < TILES;t++)
		{
			write_short(g_TK[id][t])
			write_short(min(g_TN[id][t],32767))
		}
		message_end()
		g_Tell[id] &= ~TELL_GRID
	}

	if(g_Tell[id] & TELL_RESULT)
	{
		if(!ARP_CraftBudget(id))
			return
		new r = g_Makes[id],why[NEED],what[NEED]
		if(r >= 0 && !g_Left[id])
			why_not(id,r,why,charsmax(why))
		if(r >= 0)
			shown(id,r,what,charsmax(what))
		msg(id,OP_RESULT)
		write_byte(r >= 0 ? 1 : 0)
		if(r >= 0)
		{
			write_short(g_ROuts[r] ? g_ROut[r][0] : 0)
			write_short(g_ROuts[r] ? g_ROutN[r][0] : 0)
			write_short(g_Times[id])
			write_short(g_RSecs[r])
			write_byte(chance(id,r))
			write_long(g_RPrice[r])
			write_byte(g_RSkill[r])
			write_string(g_RName[r])
			write_string(what)
			write_string(why)
		}
		message_end()
		g_Tell[id] &= ~TELL_RESULT
	}

	if(g_Tell[id] & TELL_WORK)
	{
		if(!ARP_CraftBudget(id))
			return
		msg(id,OP_WORK)
		write_short(g_Left[id] ? floatround((g_To[id] - g_From[id]) * 10.0) : 0)
		write_short(g_Left[id] ? floatround((get_gametime() - g_From[id]) * 10.0) : 0)
		write_byte(min(g_Left[id],255))
		message_end()
		g_Tell[id] &= ~TELL_WORK
	}

	if(!(g_Tell[id] & TELL_LIST))
		return

	// the recipes whose line has changed, a run at a time
	static need[4][NEED],sig[4],st[4]
	for(new i;i < g_Orders[id];)
	{
		new first = i,n,size = 3
		while(i < g_Orders[id] && n < 4)
		{
			new r = g_Order[id][i]
			st[n] = state_of(id,r,need[n],NEED - 1)
			sig[n] = st[n]
			for(new k;need[n][k];k++)
				sig[n] = (sig[n] * 31 + need[n][k]) & 0x3FFFFFFF
			new len = 5 + strlen(g_RName[r]) + strlen(need[n])
			if(sig[n] == g_Told[id][i] || size + len > 188)
				break
			size += len
			n++
			i++
		}
		if(!n)
		{
			i++
			continue
		}
		if(!ARP_CraftBudget(id))
			return
		msg(id,OP_RECIPES)
		write_byte(first)
		write_byte(n)
		for(new k;k < n;k++)
		{
			new r = g_Order[id][first + k]
			write_short(g_ROuts[r] ? g_ROut[r][0] : 0)
			write_byte(st[k] | (g_RPat[r] ? 16 : 0))
			write_string(g_RName[r])
			write_string(need[k])
			g_Told[id][first + k] = sig[k]
		}
		message_end()
	}
	g_Tell[id] &= ~TELL_LIST
}

// ---------------------------------------------------------------------------------------------------------------------- a game without the window

menu_recipes(id,page)
{
	new k = g_BK[g_At[id] - 1],m = menu_create(g_KName[k],"MenuPick"),text[96],info[8],need[NEED]
	for(new i;i < g_Orders[id];i++)
	{
		new r = g_Order[id][i],st = state_of(id,r,need,charsmax(need))
		if(st == ST_READY)
			formatex(text,charsmax(text),"%s (enough for %d, %d s)",g_RName[r],could(id,r),g_RSecs[r])
		else
			formatex(text,charsmax(text),"%s - %s%s",g_RName[r],st == ST_MISSING ? "missing " : "",need)
		num_to_str(i,info,charsmax(info))
		menu_additem(m,text,info)
	}
	arpvgui_menu_display(id,m,"arpcraft.list",g_KName[k],"MenuPick",page)
}

public MenuPick(id,menu,item)
{
	new access,info[8],text[4],callback
	if(item != MENU_EXIT)
		menu_item_getinfo(menu,item,access,info,charsmax(info),text,charsmax(text),callback)
	menu_destroy(menu)
	if(!g_At[id] || g_Win[id] || g_Left[id])
		return PLUGIN_HANDLED
	if(item == MENU_EXIT || !is_user_alive(id))
	{
		leave(id,-1)
		return PLUGIN_HANDLED
	}

	new i = str_to_num(info)
	if(i < 0 || i >= g_Orders[id])
		return PLUGIN_HANDLED
	lay(id,g_Order[id][i],1)
	if(start(id,1))
		ARP_ClientPrint(id,"Making %s: %d seconds. Stay where you are.",g_RName[g_Makes[id]],g_RSecs[g_Makes[id]])
	else if(g_At[id])
		menu_recipes(id,item / 7)

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- the tick and the use key

bench_of(ent)
{
	if(ent <= MAX_PLAYERS || !pev_valid(ent) || pev(ent,pev_iuser2) != BN_MAGIC)
		return -1
	new b = pev(ent,pev_iuser1)

	return b >= 0 && b < BENCHES && g_BOn[b] && g_BEnt[b] == ent ? b : -1
}

aimed(id)
{
	new ent,body
	get_user_aiming(id,ent,body,get_pcvar_num(p_Reach))

	return bench_of(ent)
}

bool:owns(id,b)
{
	new key[36]
	ARP_GetUserKey(id,key,charsmax(key))

	return g_BOwner[b][0] && equal(key,g_BOwner[b])
}

// how far he is from the bench's box
Float:away(id,b)
{
	new Float:at[3],Float:d,Float:half[2]
	pev(id,pev_origin,at)
	half[0] = g_BYaw[b] % 180 ? 30.0 : 15.0
	half[1] = g_BYaw[b] % 180 ? 15.0 : 30.0
	for(new i;i < 2;i++)
	{
		new Float:off = floatmax(floatabs(at[i] - g_BAt[b][i]) - half[i],0.0)
		d += off * off
	}

	return floatsqroot(d) + floatmax(floatabs(at[2] - 36.0 - g_BAt[b][2]) - 40.0,0.0)
}

public client_PreThink(id)
{
	if(!(pev(id,pev_button) & IN_USE) || (pev(id,pev_oldbuttons) & IN_USE) || !is_user_alive(id) || is_user_bot(id) || !on())
		return

	new b = aimed(id)
	if(b < 0 || !ARP_PlayerReady(id))
		return

	if(g_At[id] == b + 1)
	{
		if(!g_Left[id])
			leave(id,0)
	}
	else if(g_Fixing[id])
		fix_stop(g_Fixing[id] - 1,"The repair stopped^nNothing was paid")
	else if(g_BHp[b] <= 0.0 || ((pev(id,pev_button) & IN_DUCK) && (owns(id,b) || hurt(b) || ship_boss(id,b))))
		menu_owner(id,b)
	else
		begin(id,b)
}

public Tick()
{
	static beat
	new Float:now = get_gametime()
	beat++
	if(!on())
	{
		for(new id = 1;id <= MAX_PLAYERS;id++)
		{
			if(g_At[id])
				leave(id,0)
			if(g_Fixing[id])
				fix_stop(g_Fixing[id] - 1,"")
		}
		return
	}
	for(new b;b < BENCHES;b++)
		if(g_BOn[b])
		{
			if(g_BFix[b])
				fix_tick(b,now)
			else
				smoulder(b,now)
		}

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue

		if(!g_At[id])
		{
			if(beat % 5 == id % 5 && is_user_alive(id) && h9vgui_supported(id))
				hint(id,now)
			continue
		}

		new b = g_At[id] - 1
		if(!is_user_alive(id) || !g_BOn[b] || away(id,b) > get_pcvar_float(p_Reach))
		{
			if(g_Left[id])
				ARP_ClientPrint(id,"You stopped crafting. Nothing was used up.")
			leave(id,1)
			continue
		}
		if(g_Left[id])
			working(id,now)
		if(!g_At[id])
			continue
		if(now >= g_Check[id])
		{
			// his items and his money may have changed
			g_Check[id] = now + 1.0
			agree(id)
			g_Tell[id] |= TELL_LIST
			if(g_Makes[id] >= 0 && !g_Left[id])
				g_Tell[id] |= TELL_RESULT
		}
		if(g_Tell[id] || !g_Seq[id] || ARP_CraftShown(id) != g_Seq[id])
			flush(id)
	}
}

// what he looks at
hint(id,Float:now)
{
	new b = aimed(id),text[128],left[32],bool:bad
	if(b < 0)
	{
		g_LookAt[id] = 0
		return
	}
	if(g_LookAt[id] == b + 1 && now < g_Look[id])
		return

	g_LookAt[id] = b + 1
	g_Look[id] = now + 0.5
	bad = hurt(b)
	if(g_BHp[b] <= 0.0)
		formatex(text,charsmax(text),"%s: out of order^nE: repair it",g_KName[g_BK[b]])
	else
	{
		if(bad)
			formatex(left,charsmax(left),": %d%% left",whole(b))
		formatex(text,charsmax(text),"%s%s^nE: craft%s",g_KName[g_BK[b]],left,bad ? (owns(id,b) ? "   CTRL+E: repair it, turn it" : "   CTRL+E: repair it") : owns(id,b) ? "   CTRL+E: turn it or pack it up" : ship_boss(id,b) ? "   CTRL+E: pack it up" : "")
	}
	if(g_BHp[b] < 33.0)
		h9vgui_notice(id,"arpcraft.hint",H9V_NOTICE_BANNER,text,0.8,0.2,255,140,110,-1.0,0.62)
	else
		h9vgui_notice(id,"arpcraft.hint",H9V_NOTICE_BANNER,text,0.8,0.2,200,200,255,-1.0,0.62)
}

// ---------------------------------------------------------------------------------------------------------------------- the benches in the world

// The engine's boxes do not turn: a bench looks along an axis of the map
turned(Float:yaw)
{
	new t = floatround(yaw / 90.0) * 90 % 360

	return t < 0 ? t + 360 : t
}

ent_make(b)
{
	if(!g_KHas[g_BK[b]] || g_BEnt[b])
		return

	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!pev_valid(ent))
		return

	set_pev(ent,pev_classname,BN_CLASS)
	engfunc(EngFunc_SetModel,ent,g_KModel[g_BK[b]])
	set_pev(ent,pev_movetype,MOVETYPE_NONE)
	set_pev(ent,pev_iuser1,b)
	set_pev(ent,pev_iuser2,BN_MAGIC)
	g_BEnt[b] = ent
	ent_stand(b)
	wear(b)
}

// it stands as g_BAt and g_BYaw say: its box lies along the map's axes, so a bench is turned by quarters
ent_stand(b)
{
	new ent = g_BEnt[b],Float:ang[3]
	if(!ent || !pev_valid(ent))
		return

	ang[1] = float(g_BYaw[b])
	if(g_BYaw[b] % 180)
		engfunc(EngFunc_SetSize,ent,Float:{-30.0,-15.0,0.0},Float:{30.0,15.0,38.0})
	else
		engfunc(EngFunc_SetSize,ent,Float:{-15.0,-30.0,0.0},Float:{15.0,30.0,38.0})
	set_pev(ent,pev_solid,SOLID_BBOX)
	set_pev(ent,pev_angles,ang)
	engfunc(EngFunc_SetOrigin,ent,g_BAt[b])
}

// the next quarter to which it can be turned where it stands, as somebody before it sees it; -1 when there is no room for any
turn_to(id,b,bool:free)
{
	new Float:eye[3],Float:ofs[3],Float:at[3],to = -1,ent = g_BEnt[b]
	pev(id,pev_origin,eye)
	pev(id,pev_view_ofs,ofs)
	for(new i;i < 3;i++)
		eye[i] += ofs[i]
	// the bench itself is not in its own way
	if(ent && pev_valid(ent))
		set_pev(ent,pev_solid,SOLID_NOT)
	for(new i = 1;i < 4 && to < 0;i++)
	{
		at = g_BAt[b]
		at[2] += 37.0
		if(fits(id,at,eye,(g_BYaw[b] + i * 90) % 360) && (free || !walls_off(at,(g_BYaw[b] + i * 90) % 360)))
			to = (g_BYaw[b] + i * 90) % 360
	}
	ent_stand(b)

	return to
}

bench_new(num,const Float:at[3],yaw,const kind[],const owner[],const name[])
{
	new b = -1
	for(new i;i < BENCHES && b < 0;i++)
		if(!g_BOn[i])
			b = i
	if(b < 0)
		return -1

	g_BOn[b] = true
	g_BNum[b] = num
	g_BAt[b][0] = at[0]
	g_BAt[b][1] = at[1]
	g_BAt[b][2] = at[2]
	g_BYaw[b] = yaw
	copy(g_BKind[b],charsmax(g_BKind[]),kind)
	g_BK[b] = max(kind_of(kind),0)
	copy(g_BOwner[b],charsmax(g_BOwner[]),owner)
	copy(g_BName[b],charsmax(g_BName[]),name)
	g_BEnt[b] = 0
	g_BSeen[b] = true
	g_BShip[b] = 0
	g_BSlot[b] = 0
	g_BHp[b] = 100.0
	g_BSmoke[b] = 0.0
	g_BTold[b] = 0.0
	g_BFix[b] = 0
	ent_make(b)

	return b
}

bench_off(b)
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_At[id] == b + 1)
			leave(id,1)
	if(g_BFix[b])
		fix_stop(b,"The bench is gone^nNothing was paid")

	new ent = g_BEnt[b]
	g_BEnt[b] = 0
	g_BOn[b] = false
	if(ent && pev_valid(ent) && pev(ent,pev_iuser2) == BN_MAGIC)
		engfunc(EngFunc_RemoveEntity,ent)
}

// the benches that stand on the map: one aboard a ship is not counted (arp_h9_craft_map)
benches()
{
	new n
	for(new b;b < BENCHES;b++)
		if(g_BOn[b] && !g_BShip[b])
			n++

	return n
}

// all that stand here, aboard ships too
benches_all()
{
	new n
	for(new b;b < BENCHES;b++)
		if(g_BOn[b])
			n++

	return n
}

// ---- aboard a ship (ARP_H9Ships keeps it with the ship: docs\ARP_SHIPS.txt, 1)

bool:ships_begin(const func[])
	return runs("ARP_H9Ships.amxx") && callfunc_begin(func,"ARP_H9Ships.amxx") == 1

// The ship whose deck is under this spot: its number; 0 none; -1 he may not set a bench down there (ARP_H9Ships told him why). id 0: which ship only
ship_at(id,const Float:at[3])
{
	if(!ships_begin("H9Ships_BenchAt"))
		return 0
	callfunc_push_int(id)
	callfunc_push_float(at[0])
	callfunc_push_float(at[1])
	callfunc_push_float(at[2])

	return callfunc_end()
}

// ARP_H9Ships forgets it: destroyed for good, or taken away by an admin. False: it could not be asked
bool:ship_lost(b,const why[])
{
	if(!ships_begin("H9Ships_BenchGone"))
		return false
	callfunc_push_int(g_BShip[b])
	callfunc_push_int(g_BSlot[b])
	callfunc_push_str(why,false)

	return callfunc_end() == 1
}

bool:ship_turned(b)
{
	if(!ships_begin("H9Ships_BenchTurn"))
		return false
	callfunc_push_int(g_BShip[b])
	callfunc_push_int(g_BSlot[b])
	callfunc_push_int(g_BYaw[b])

	return callfunc_end() == 1
}

// Somebody else's bench aboard, and he is the ship's owner or crew who may manage the crew (ARP_H9Ships): he may pack it up as well
bool:ship_boss(id,b)
{
	if(!g_BShip[b] || owns(id,b) || !ships_begin("H9Ships_BenchBoss"))
		return false
	callfunc_push_int(id)
	callfunc_push_int(g_BShip[b])

	return callfunc_end() == 1
}

// "Pack it up (ship's owner)": the bench leaves the ship, and ARP_H9Ships gives its item, in the same step, to the bench's owner when he plays here and has room,
// else puts it into the ship's hold, else gives it to him; it tells them both (docs\ARP_CRAFTING.txt, 1)
boss_pack(id,b)
{
	if(!ship_boss(id,b) || g_Waiting[id])
		return
	// else packing it up would be a repair for nothing
	if(hurt(b))
	{
		ARP_ClientPrint(id,"Repair it first: a damaged bench is not packed up.")
		return
	}
	new done
	if(ships_begin("H9Ships_BenchClear"))
	{
		callfunc_push_int(id)
		callfunc_push_int(g_BShip[b])
		callfunc_push_int(g_BSlot[b])
		callfunc_push_int(g_KItem[g_BK[b]])
		done = callfunc_end()
	}
	if(done > 0)
		bench_off(b)
	else if(!done)
		ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
}

// ARP_H9Ships: the ship rests, and its bench stands here (health: tenths of a percent, -1 whole). Again for one that stands: it is put there. 1 when it stands
public H9Craft_ShipShow(ship,slot,Float:x,Float:y,Float:z,yaw,const kind[],const owner[],const name[],health)
{
	new Float:at[3],b = -1
	if(!on() || ship < 1 || slot < 1 || slot > 15 || kind_of(kind) < 0)
		return 0
	at[0] = x
	at[1] = y
	at[2] = z
	for(new i;i < BENCHES && b < 0;i++)
		if(g_BOn[i] && g_BShip[i] == ship && g_BSlot[i] == slot)
			b = i
	if(b >= 0)
	{
		g_BAt[b] = at
		g_BYaw[b] = turned(float(yaw))
		ent_stand(b)
		return 1
	}
	b = bench_new(-(ship * 16 + slot),at,turned(float(yaw)),kind,owner,name)
	if(b < 0)
		return 0
	g_BShip[b] = ship
	g_BSlot[b] = slot
	if(health >= 0)
	{
		g_BHp[b] = floatclamp(float(health) / 10.0,0.0,100.0)
		wear(b)
	}

	return 1
}

// ARP_H9Ships: the ship goes (lifts off, is stashed, leaves). Its benches go with it, their health kept there until the map changes
public H9Craft_ShipHide(ship)
{
	new n
	for(new b;b < BENCHES;b++)
	{
		if(!g_BOn[b] || g_BShip[b] != ship)
			continue
		if(ships_begin("H9Ships_BenchHp"))
		{
			callfunc_push_int(ship)
			callfunc_push_int(g_BSlot[b])
			callfunc_push_int(hurt(b) ? floatround(g_BHp[b] * 10.0) : -1)
			callfunc_end()
		}
		bench_off(b)
		n++
	}

	return n
}

by_num(num)
{
	for(new b;b < BENCHES;b++)
		if(g_BOn[b] && g_BNum[b] == num)
			return b

	return -1
}

// the place before him where a bench fits: on the ground, in his sight, with nothing in it
bool:spot(id,Float:out[3],&yaw)
{
	new Float:from[3],Float:ang[3],Float:eye[3]
	pev(id,pev_origin,from)
	pev(id,pev_v_angle,ang)
	pev(id,pev_view_ofs,eye)
	for(new i;i < 3;i++)
		eye[i] += from[i]
	// its front looks at him
	yaw = turned(ang[1] + 180.0)

	for(new Float:dist = 56.0;dist <= 96.0;dist += 10.0)
	{
		out[0] = from[0] + floatcos(ang[1],degrees) * dist
		out[1] = from[1] + floatsin(ang[1],degrees) * dist
		out[2] = from[2]
		if(fits(id,out,eye,yaw))
			return true
	}

	return false
}

// three standing players beside each other have room there, on one floor
bool:fits(skip,Float:at[3],const Float:eye[3],yaw)
{
	new tr = create_tr2(),bool:ok = true,Float:p[3],Float:down[3],Float:end[3],Float:part,Float:low = 99999.0,Float:high = -99999.0
	for(new i = -1;i <= 1 && ok;i++)
	{
		p[0] = at[0] + (yaw % 180 ? 14.0 * i : 0.0)
		p[1] = at[1] + (yaw % 180 ? 0.0 : 14.0 * i)
		p[2] = at[2]
		engfunc(EngFunc_TraceHull,p,p,DONT_IGNORE_MONSTERS,HULL_HUMAN,skip,tr)
		ok = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
		if(!ok)
			break
		engfunc(EngFunc_TraceLine,eye,p,IGNORE_MONSTERS,skip,tr)
		get_tr2(tr,TR_flFraction,part)
		ok = part >= 1.0
		if(!ok)
			break
		down[0] = p[0]
		down[1] = p[1]
		down[2] = p[2] - 80.0
		engfunc(EngFunc_TraceLine,p,down,IGNORE_MONSTERS,skip,tr)
		get_tr2(tr,TR_flFraction,part)
		get_tr2(tr,TR_vecEndPos,end)
		ok = part < 1.0
		low = floatmin(low,end[2])
		high = floatmax(high,end[2])
	}
	free_tr2(tr)
	if(!ok || high - low > 6.0 || engfunc(EngFunc_PointContents,at) != CONTENTS_EMPTY)
		return false

	at[2] = high

	return true
}

// Whether a bench there would shut a passage: people could walk across where it stands, and would find no way round its ends. at: the middle of its underside
bool:walls_off(const Float:at[3],yaw)
{
	// the places round it where somebody could stand: [along it + 1][before and behind it + 1]
	new bool:open[3][3],tr = create_tr2(),Float:p[3]
	for(new i;i < 3;i++)
		for(new k;k < 3;k++)
		{
			if(i == 1 && k == 1)
				continue
			new Float:along = 48.0 * (i - 1),Float:off = 33.0 * (k - 1)
			p[0] = at[0] + (yaw % 180 ? along : off)
			p[1] = at[1] + (yaw % 180 ? off : along)
			p[2] = at[2] + 38.0
			engfunc(EngFunc_TraceHull,p,p,IGNORE_MONSTERS,HULL_HUMAN,0,tr)
			open[i][k] = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
		}
	free_tr2(tr)

	new bool:left = open[0][0] && open[0][1] && open[0][2],bool:right = open[2][0] && open[2][1] && open[2][2]
	new bool:front = open[0][0] && open[1][0] && open[2][0],bool:back = open[0][2] && open[1][2] && open[2][2]

	return (open[1][0] && open[1][2] && !left && !right) || (open[0][1] && open[2][1] && !front && !back)
}

// what a bench may not stand next to; "" when nothing is there
near_what(const Float:at[3],out[],len)
{
	new const what[][] = {"func_door","func_door_rotating","info_player_start","info_player_deathmatch","info_player_coop","func_button","trigger_teleport","func_ladder","arp_npc"}
	new const word[][] = {"a door","a door","a spawn point","a spawn point","a spawn point","a button","a teleporter","a ladder","somebody who works here"}
	new class[32],Float:from[3],ent = -1
	out[0] = 0
	from[0] = at[0]
	from[1] = at[1]
	from[2] = at[2] + 30.0
	while((ent = h9_sphere_next(ent,from,64.0)) > 0)
	{
		if(!pev_valid(ent))
			continue
		pev(ent,pev_classname,class,charsmax(class))
		for(new i;i < sizeof what;i++)
			if(equali(class,what[i]))
				copy(out,len,word[i])
	}
	for(new b;b < BENCHES;b++)
		if(g_BOn[b] && get_distance_f(g_BAt[b],at) < get_pcvar_float(p_Apart))
			copy(out,len,"another bench")
}

// the item: he sets his bench down
public _Bench(id,item)
{
	new k
	while(k < g_Kinds && g_KItem[k] != item)
		k++
	if(!on() || !is_user_alive(id) || g_Books == BOOKS_WAIT || k >= g_Kinds || !g_KHas[k])
	{
		ARP_ClientPrint(id,"You cannot set it down now.")
		return
	}
	if(g_Waiting[id])
	{
		ARP_ClientPrint(id,"One moment: what you did before is still being written.")
		return
	}

	new Float:at[3],yaw,what[32],key[36],name[33],mine
	ARP_GetUserKey(id,key,charsmax(key))
	for(new b;b < BENCHES;b++)
		if(g_BOn[b] && g_BK[b] == k && equal(g_BOwner[b],key))
			mine++
	if(mine >= get_pcvar_num(p_Own))
	{
		ARP_ClientPrint(id,"You have a %s on this map already. Pack it up first: CTRL+E on it.",g_KName[k])
		return
	}
	if(!(pev(id,pev_flags) & FL_ONGROUND) || !spot(id,at,yaw))
	{
		ARP_ClientPrint(id,"There is no room for a bench before you.")
		return
	}
	// on the deck of a ship it belongs to the ship, and does not count for the map
	new ship = ship_at(id,at)
	if(ship < 0)
		return
	if(!ship && get_cvar_num("arp_h9_adventure_on") > 0)
	{
		ARP_ClientPrint(id,"A bench stands in a town, or aboard a ship, not out here.")
		return
	}
	if(!ship && benches() >= min(get_pcvar_num(p_Most),BENCHES))
	{
		ARP_ClientPrint(id,"There are enough benches on this map.")
		return
	}
	if(ship && benches_all() >= BENCHES)
	{
		ARP_ClientPrint(id,"No more benches can stand here.")
		return
	}
	near_what(at,what,charsmax(what))
	if(what[0])
	{
		ARP_ClientPrint(id,"That is too near to %s.",what)
		return
	}
	if(walls_off(at,yaw))
	{
		ARP_ClientPrint(id,"It would block the way here. Set it against a wall.")
		return
	}

	// aboard: ARP_H9Ships takes the item and keeps the bench with the ship, in one step, and has it stand (H9Craft_ShipShow)
	if(ship)
	{
		get_user_name(id,name,charsmax(name))
		new slot
		if(ships_begin("H9Ships_BenchPut"))
		{
			callfunc_push_int(id)
			callfunc_push_int(ship)
			callfunc_push_int(item)
			callfunc_push_str(g_KWord[k],false)
			callfunc_push_str(key,false)
			callfunc_push_str(name,false)
			callfunc_push_float(at[0])
			callfunc_push_float(at[1])
			callfunc_push_float(at[2])
			callfunc_push_int(yaw)
			slot = callfunc_end()
		}
		if(slot < 1)
		{
			ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
			return
		}
		ARP_ClientPrint(id,"Your bench stands aboard the ship and belongs to it: it goes wherever the ship goes. E on it opens it, CTRL+E turns it or packs it up.")
		h9vgui_notice(id,"arpcraft.note",H9V_NOTICE_BANNER,"Your bench stands aboard^nIt goes where the ship goes",4.0,0.5,150,220,150,-1.0,0.45)
		return
	}

	// the item goes first: a crash in between may lose a bench but never double one
	new had = ARP_GetUserItemNum(id,item)
	if(had < 1)
		return
	ARP_SetUserItemNum(id,item,had - 1)
	get_user_name(id,name,charsmax(name))
	if(g_Books == BOOKS_CENTRAL)
	{
		if(!op(id,ASK_PUT,"^"act^":^"put^",^"kind^":^"%s^",^"map^":^"%s^",^"at^":[%d,%d,%d,%d]",g_KWord[k],g_Map,floatround(at[0]),floatround(at[1]),floatround(at[2]),yaw))
		{
			ARP_SetUserItemNum(id,item,had)
			ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
		}
		else
			g_WaitKind[id] = k
		return
	}

	ARP_SaveUser(id)
	row_add(bench_new(g_NextNum++,at,yaw,g_KWord[k],key,name))
	stands(id)
}

stands(id)
{
	ARP_ClientPrint(id,"Your bench stands. E on it opens it, CTRL+E turns it or packs it up. Anybody can craft at it.")
	h9vgui_notice(id,"arpcraft.note",H9V_NOTICE_BANNER,"Your bench stands^nE on it opens it",4.0,0.5,150,220,150,-1.0,0.45)
}

// a line of the menu below: the bench's number and what to do with it
menu_line(m,b,const text[],what)
{
	new info[16]
	formatex(info,charsmax(info),"%d %d",g_BNum[b],what)
	menu_additem(m,text,info)
}

// of a bench: its owner's, and anybody's when it is damaged
menu_owner(id,b)
{
	new k = g_BK[b],head[64],text[64],bool:bad = hurt(b)
	if(bad)
		formatex(head,charsmax(head),"%s: %s",g_KName[k],g_BHp[b] <= 0.0 ? "out of order" : "damaged")
	else
		copy(head,charsmax(head),g_KName[k])

	new m = menu_create(head,"MenuOwner")
	if(g_BHp[b] > 0.0)
		menu_line(m,b,"Craft",OWN_CRAFT)
	if(bad)
	{
		formatex(text,charsmax(text),"Repair it: $%d, %d seconds",fix_cost(b),fix_secs(b))
		menu_line(m,b,text,OWN_FIX)
	}
	if(owns(id,b))
	{
		menu_line(m,b,"Turn it",OWN_TURN)
		menu_line(m,b,bad ? "Pack it up (repair it first)" : "Pack it up",OWN_PACK)
	}
	// somebody else's bench aboard: the ship's owner, and crew who may manage the crew, pack it up too (ARP_H9Ships says where its item goes)
	else if(ship_boss(id,b))
		menu_line(m,b,"Pack it up (ship's owner)",OWN_BOSS)
	arpvgui_menu_display(id,m,"arpcraft.own",head,"MenuOwner")
}

public MenuOwner(id,menu,item)
{
	new access,info[16],text[4],callback,num[12],act[4]
	if(item != MENU_EXIT)
		menu_item_getinfo(menu,item,access,info,charsmax(info),text,charsmax(text),callback)
	menu_destroy(menu)
	if(item == MENU_EXIT || !is_user_alive(id) || !on())
		return PLUGIN_HANDLED

	parse(info,num,charsmax(num),act,charsmax(act))
	new b = by_num(str_to_num(num)),what = str_to_num(act)
	if(b < 0 || away(id,b) > get_pcvar_float(p_Reach))
		return PLUGIN_HANDLED
	if(what == OWN_CRAFT)
	{
		begin(id,b)
		return PLUGIN_HANDLED
	}
	if(what == OWN_FIX)
	{
		fix_start(id,b)
		return PLUGIN_HANDLED
	}
	if(what == OWN_BOSS)
	{
		boss_pack(id,b)
		return PLUGIN_HANDLED
	}
	if(!owns(id,b))
		return PLUGIN_HANDLED

	new thing = g_KItem[g_BK[b]],had = ARP_GetUserItemNum(id,thing)
	if(g_Waiting[id])
		return PLUGIN_HANDLED
	if(what == OWN_TURN)
	{
		new yaw = turn_to(id,b,false)
		if(yaw < 0)
			ARP_ClientPrint(id,"There is no room to turn it here, or it would block the way.")
		else if(g_BShip[b])
		{
			g_BYaw[b] = yaw
			ent_stand(b)
			ship_turned(b)
		}
		else if(g_Books == BOOKS_CENTRAL)
		{
			if(!op(id,ASK_TURN,"^"act^":^"turn^",^"bench^":%d,^"yaw^":%d",g_BNum[b],yaw))
				ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
		}
		else
		{
			g_BYaw[b] = yaw
			ent_stand(b)
			row_turn(b)
		}
		// again, until it stands as he wants it
		if(yaw >= 0)
			menu_owner(id,b)
		return PLUGIN_HANDLED
	}
	// else packing it up would be a repair for nothing
	if(hurt(b))
	{
		ARP_ClientPrint(id,"Repair it first: a damaged bench is not packed up.")
		return PLUGIN_HANDLED
	}
	if(ARP_InvRoom(id,thing,1) < 1)
	{
		ARP_ClientPrint(id,"Your inventory is full.")
		return PLUGIN_HANDLED
	}
	// aboard: the ship lets it go and the item is his, in one step
	if(g_BShip[b])
	{
		new done
		if(ships_begin("H9Ships_BenchTake"))
		{
			callfunc_push_int(id)
			callfunc_push_int(g_BShip[b])
			callfunc_push_int(g_BSlot[b])
			callfunc_push_int(thing)
			done = callfunc_end()
		}
		if(done != 1)
		{
			ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
			return PLUGIN_HANDLED
		}
		bench_off(b)
		ARP_ClientPrint(id,"You packed your bench up.")
		return PLUGIN_HANDLED
	}
	if(g_Books == BOOKS_CENTRAL)
	{
		// the item is in the save that takes the bench away
		ARP_SetUserItemNum(id,thing,had + 1)
		if(!op(id,ASK_TAKE,"^"act^":^"take^",^"bench^":%d",g_BNum[b]))
		{
			ARP_SetUserItemNum(id,thing,had)
			ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
		}
		else
			g_WaitKind[id] = g_BK[b]
		return PLUGIN_HANDLED
	}

	row_del(g_BNum[b])
	bench_off(b)
	ARP_SetUserItemNum(id,thing,had + 1)
	ARP_SaveUser(id)
	ARP_ClientPrint(id,"You packed your bench up.")

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- damage and repair

bool:hurt(b)
	return g_BHp[b] < 99.5

// what is left of it, in whole percent: 1 as long as it works
whole(b)
	return g_BHp[b] <= 0.0 ? 0 : clamp(floatround(g_BHp[b]),1,100)

// its looks and whether it can be hit, by what is left of it
wear(b)
{
	new ent = g_BEnt[b],Float:under = get_pcvar_float(p_Wear)
	if(!ent || !pev_valid(ent))
		return
	set_pev(ent,pev_skin,g_BHp[b] <= 0.0 || g_BHp[b] < under * 0.5 ? 2 : g_BHp[b] < under ? 1 : 0)
	set_pev(ent,pev_takedamage,g_BHp[b] > 0.0 && get_pcvar_float(p_Health) > 0.0 ? DAMAGE_YES : DAMAGE_NO)
	set_pev(ent,pev_health,floatmax(g_BHp[b],1.0))
}

spark(const Float:at[3])
{
	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
	write_byte(TE_SPARKS)
	engfunc(EngFunc_WriteCoord,at[0])
	engfunc(EngFunc_WriteCoord,at[1])
	engfunc(EngFunc_WriteCoord,at[2])
	message_end()
}

// a place on it: above its floor, anywhere along it
place(b,Float:up,Float:out[3])
{
	new Float:along = random_float(-26.0,26.0),Float:off = random_float(-12.0,12.0)
	out[0] = g_BAt[b][0] + (g_BYaw[b] % 180 ? along : off)
	out[1] = g_BAt[b][1] + (g_BYaw[b] % 180 ? off : along)
	out[2] = g_BAt[b][2] + up
}

// one of the sounds that are there, from the bench
clang(b,const sounds[][],const bool:ok[],count,Float:loud)
{
	new pick = random(count)
	for(new i;i < count && !ok[pick];i++)
		pick = (pick + 1) % count
	if(ok[pick] && g_BEnt[b] && pev_valid(g_BEnt[b]))
		engfunc(EngFunc_EmitSound,g_BEnt[b],CHAN_BODY,sounds[pick],loud,ATTN_NORM,0,random_num(92,108))
}

public BenchTraced(ent,attacker,Float:damage,Float:dir[3],tr,bits)
{
	new Float:at[3]
	if(bench_of(ent) < 0)
		return HAM_IGNORED
	get_tr2(tr,TR_vecEndPos,at)
	spark(at)

	return HAM_IGNORED
}

public BenchHurt(ent,inflictor,attacker,Float:damage,bits)
{
	new b = bench_of(ent),Float:now = get_gametime(),Float:full = get_pcvar_float(p_Health)
	if(b < 0)
		return HAM_IGNORED
	if(!on() || damage <= 0.0 || full <= 0.0 || g_BHp[b] <= 0.0)
		return HAM_SUPERCEDE

	g_BHp[b] = floatmax(g_BHp[b] - damage * 100.0 / full,0.0)
	if(g_BFix[b])
		fix_stop(b,"The bench was hit^nNothing was paid")
	clang(b,g_HitSnd,g_HitOk,sizeof g_HitSnd,0.9)
	if(g_BHp[b] <= 0.0)
		broken(b,attacker)
	else
	{
		wear(b)
		if(now >= g_BTold[b])
		{
			g_BTold[b] = now + 20.0
			owner_tell(b,"is being damaged")
		}
	}

	return HAM_SUPERCEDE
}

// the player whose bench it is, 0 when he is not here
owner_of(b)
{
	if(g_BOwner[b][0])
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(is_user_connected(id) && !is_user_bot(id) && owns(id,b))
				return id

	return 0
}

owner_tell(b,const what[])
{
	new id = owner_of(b),text[96]
	if(!id)
		return
	formatex(text,charsmax(text),"Your %s %s",g_KName[g_BK[b]],what)
	ARP_ClientPrint(id,"%s.",text)
	h9vgui_notice(id,"arpcraft.note",H9V_NOTICE_BANNER,text,4.0,0.5,255,90,90,-1.0,0.45)
}

// nothing is left of it: out of order, or gone for good
broken(b,attacker)
{
	new mode = get_pcvar_num(p_Destroy),bool:gone = g_BOwner[b][0] && (mode > 1 || (mode == 1 && owner_of(b))),by[33] = "something",Float:none[3],num = g_BNum[b]
	if(attacker >= 1 && attacker <= MAX_PLAYERS && is_user_connected(attacker))
		get_user_name(attacker,by,charsmax(by))

	// what the books do not hear of stays: it would stand there again in a minute, or when its ship comes back
	if(gone && g_BShip[b])
	{
		if(!ship_lost(b,"a bench aboard was destroyed"))
			gone = false
	}
	else if(gone && g_Books == BOOKS_CENTRAL && !central_ask(0,num,"",none,-1))
		gone = false
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_At[id] == b + 1)
		{
			ARP_ClientPrint(id,"The bench is broken.%s",g_Left[id] ? " Nothing was used up." : "")
			leave(id,1)
		}
	ARP_Log("Crafting on %s: bench %d (%s) of %s %s by ^"%s^"",g_Map,num,g_BKind[b],g_BOwner[b][0] ? g_BName[b] : "the server",gone ? "destroyed" : "broken down",by)
	owner_tell(b,gone ? "was destroyed" : "broke down")
	burst(b,gone)
	if(!gone)
	{
		wear(b)
		return
	}
	if(g_Books == BOOKS_LOCAL && !g_BShip[b])
		row_del(num)
	bench_off(b)
}

burst(b,bool:gone)
{
	new Float:at[3]
	at[0] = g_BAt[b][0]
	at[1] = g_BAt[b][1]
	at[2] = g_BAt[b][2] + 30.0
	if(g_Boom)
	{
		engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
		write_byte(TE_EXPLOSION)
		engfunc(EngFunc_WriteCoord,at[0])
		engfunc(EngFunc_WriteCoord,at[1])
		engfunc(EngFunc_WriteCoord,at[2] + 8.0)
		write_short(g_Boom)
		write_byte(gone ? 14 : 8)
		write_byte(20)
		write_byte(TE_EXPLFLAG_NOSOUND)
		message_end()
	}
	gibs(b,at,g_GibMetal,gone ? 10 : 4,0x02)
	gibs(b,at,g_GibWood,gone ? 10 : 4,0x08)

	// the sound from a spot of its own: the bench goes now
	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!pev_valid(ent))
		return
	engfunc(EngFunc_SetOrigin,ent,at)
	for(new i;i < sizeof g_GoneSnd;i++)
		if(g_GoneOk[i])
			engfunc(EngFunc_EmitSound,ent,i ? CHAN_ITEM : CHAN_BODY,g_GoneSnd[i],1.0,ATTN_NORM,0,random_num(88,100))
	set_pev(ent,pev_iuser2,BN_MAGIC + 1)
	set_task(4.0,"SpotGone",ent)
}

public SpotGone(ent)
	if(pev_valid(ent) && pev(ent,pev_iuser2) == BN_MAGIC + 1)
		engfunc(EngFunc_RemoveEntity,ent)

gibs(b,const Float:at[3],model,count,flags)
{
	if(!model)
		return
	new bool:along = bool:(g_BYaw[b] % 180)
	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
	write_byte(TE_BREAKMODEL)
	engfunc(EngFunc_WriteCoord,at[0])
	engfunc(EngFunc_WriteCoord,at[1])
	engfunc(EngFunc_WriteCoord,at[2])
	engfunc(EngFunc_WriteCoord,along ? 56.0 : 26.0)
	engfunc(EngFunc_WriteCoord,along ? 26.0 : 56.0)
	engfunc(EngFunc_WriteCoord,36.0)
	engfunc(EngFunc_WriteCoord,0.0)
	engfunc(EngFunc_WriteCoord,0.0)
	engfunc(EngFunc_WriteCoord,90.0)
	write_byte(16)
	write_short(model)
	write_byte(count)
	write_byte(50)
	write_byte(flags)
	message_end()
}

// a badly damaged bench sparks and smokes, the more often and the thicker the less is left of it
smoulder(b,Float:now)
{
	new Float:under = get_pcvar_float(p_SmokeAt),Float:at[3]
	if(under <= 0.0 || g_BHp[b] >= under || now < g_BSmoke[b])
		return
	new Float:bad = 1.0 - g_BHp[b] / under
	g_BSmoke[b] = now + 1.8 - bad + random_float(0.0,0.4)
	if(!random(2))
	{
		place(b,random_float(34.0,56.0),at)
		spark(at)
		clang(b,g_FixSnd,g_FixOk,2,0.4)
	}
	if(!g_Black)
		return
	place(b,44.0,at)
	engfunc(EngFunc_MessageBegin,MSG_PVS,SVC_TEMPENTITY,at,0)
	write_byte(TE_SPRITE)
	engfunc(EngFunc_WriteCoord,at[0])
	engfunc(EngFunc_WriteCoord,at[1])
	engfunc(EngFunc_WriteCoord,at[2] + 14.0)
	write_short(g_Black)
	write_byte(4 + floatround(bad * 4.0))
	write_byte(100)
	message_end()
}

// what repairing it costs and how long that takes, by what is missing of it
fix_cost(b)
	return floatround(max(get_pcvar_num(p_FixPrice),0) * (100.0 - g_BHp[b]) / 100.0,floatround_ceil)

fix_secs(b)
	return get_pcvar_num(p_FixTime) < 1 ? 0 : max(floatround(min(get_pcvar_num(p_FixTime),600) * (100.0 - g_BHp[b]) / 100.0,floatround_ceil),2)

bool:can_pay(id,cost)
	return cost <= max(ARP_GetUserWallet(id),0) + max(ARP_GetUserBank(id),0)

// anybody repairs a bench, as anybody crafts at one; he pays when it is done
fix_start(id,b)
{
	if(g_Fixing[id] || !hurt(b))
		return
	if(g_BFix[b])
	{
		ARP_ClientPrint(id,"Somebody repairs it already.")
		return
	}
	if(!can_pay(id,fix_cost(b)))
	{
		ARP_ClientPrint(id,"Repairing it costs $%d, which you do not have.",fix_cost(b))
		return
	}
	if(g_At[id])
		leave(id,1)

	new Float:now = get_gametime()
	g_BFix[b] = id
	g_Fixing[id] = b + 1
	g_FixFrom[b] = now
	g_FixTo[b] = now + float(fix_secs(b))
	g_FixNext[b] = now
	g_FixLeft[b] = -1
	pev(id,pev_origin,g_FixSpot[b])
	pev(id,pev_health,g_FixHp[b])
	ARP_ClientPrint(id,"You repair the bench. It costs $%d, paid when it is done. Moving away, attacking or getting hurt stops it.",fix_cost(b))
}

// text "": he is told nothing
fix_stop(b,const text[])
{
	new id = g_BFix[b]
	g_BFix[b] = 0
	if(id < 1 || id > MAX_PLAYERS)
		return
	g_Fixing[id] = 0
	if(!text[0] || !is_user_connected(id))
		return
	h9vgui_notice_bar(id,"arpcraft.fix",text,0,2.5,255,120,100,-1.0,0.3)
	ARP_ClientPrint(id,"The repair stopped. Nothing was paid.")
}

fix_tick(b,Float:now)
{
	new id = g_BFix[b],Float:at[3],Float:hp
	if(!is_user_alive(id))
	{
		fix_stop(b,"The repair stopped^nNothing was paid")
		return
	}
	pev(id,pev_origin,at)
	pev(id,pev_health,hp)
	if(get_distance_f(at,g_FixSpot[b]) > 32.0)
		fix_stop(b,"You moved away^nNothing was paid")
	else if(pev(id,pev_button) & (IN_ATTACK | IN_ATTACK2))
		fix_stop(b,"You attacked^nNothing was paid")
	else if(hp < g_FixHp[b] - 0.5)
		fix_stop(b,"You were hurt^nNothing was paid")
	if(!g_BFix[b])
		return
	g_FixHp[b] = hp
	if(now >= g_FixTo[b])
	{
		fix_done(b)
		return
	}

	new left = floatround(g_FixTo[b] - now,floatround_ceil)
	if(left != g_FixLeft[b])
	{
		new text[64]
		g_FixLeft[b] = left
		formatex(text,charsmax(text),"Repairing the bench: %d s",left)
		h9vgui_notice_bar(id,"arpcraft.fix",text,floatround((now - g_FixFrom[b]) * 1000.0 / floatmax(g_FixTo[b] - g_FixFrom[b],0.1)),1.6,200,200,120,-1.0,0.3)
	}
	if(now >= g_FixNext[b])
	{
		g_FixNext[b] = now + random_float(0.4,0.9)
		place(b,random_float(20.0,50.0),at)
		spark(at)
		clang(b,g_FixSnd,g_FixOk,sizeof g_FixSnd,0.8)
	}
}

fix_done(b)
{
	new id = g_BFix[b],cost = fix_cost(b)
	if(!can_pay(id,cost))
	{
		fix_stop(b,"You cannot pay for the repair^nIt is not done")
		return
	}
	g_BFix[b] = 0
	g_Fixing[id] = 0
	new wallet = ARP_GetUserWallet(id),cash = min(cost,max(wallet,0))
	if(cash)
		ARP_SetUserWallet(id,wallet - cash)
	if(cost > cash)
		ARP_SetUserBank(id,ARP_GetUserBank(id) - (cost - cash))
	ARP_SaveUser(id)
	// a repair is work: paid by the percent of the bench repaired (ARP_H9PiecePay, "repair")
	h9_piece_work(id,floatround(100.0 - g_BHp[b],floatround_ceil),"repair")
	g_BHp[b] = 100.0
	wear(b)
	ARP_ClientPrint(id,"The bench is repaired. It cost $%d.",cost)
	h9vgui_notice_bar(id,"arpcraft.fix","The bench is repaired",1000,3.0,150,220,150,-1.0,0.3)
}

// ---- admins

public CmdAdd(id,level,cid)
{
	if(!ARP_CmdAccess(id,cid,1) || !id)
		return PLUGIN_HANDLED
	new Float:at[3],yaw,kind[16],num
	if(!on() || g_Books == BOOKS_WAIT || benches() >= BENCHES)
	{
		console_print(id,"[ARP] No bench can be put up now: arp_h9_craft is 0, or there are %d.",BENCHES)
		return PLUGIN_HANDLED
	}
	read_argv(1,kind,charsmax(kind))
	new k = kind[0] ? kind_of(kind) : 0
	if(k < 0 || !g_KHas[k])
	{
		console_print(id,"[ARP] There is no such kind of bench, or its model is missing. The kinds:")
		for(new i;i < g_Kinds;i++)
			console_print(id,"  %s  (%s)%s",g_KWord[i],g_KName[i],g_KHas[i] ? "" : "  no model")
		return PLUGIN_HANDLED
	}
	if(!spot(id,at,yaw))
	{
		console_print(id,"[ARP] There is no room for a bench before you.")
		return PLUGIN_HANDLED
	}
	if(ship_at(0,at) > 0)
	{
		console_print(id,"[ARP] That is the deck of a ship: a bench there is its owner's or crew's, set down with the item.")
		return PLUGIN_HANDLED
	}
	copy(kind,charsmax(kind),g_KWord[k])

	if(g_Books == BOOKS_CENTRAL)
	{
		console_print(id,central_ask(id,0,kind,at,yaw) ? "[ARP] The bench is being written down; it stands in a moment." : "[ARP] HAVOC 9's server cannot be asked now.")
		return PLUGIN_HANDLED
	}

	num = g_NextNum++
	row_add(bench_new(num,at,yaw,kind,"",""))
	console_print(id,"[ARP] Bench %d stands here, for good.",num)
	told(id,"put up",num)

	return PLUGIN_HANDLED
}

public CmdRemove(id,level,cid)
{
	if(!ARP_CmdAccess(id,cid,1))
		return PLUGIN_HANDLED
	new text[12],b,num,Float:none[3]
	read_argv(1,text,charsmax(text))
	b = text[0] ? by_num(str_to_num(text)) : id ? aimed(id) : -1
	if(b < 0)
	{
		console_print(id,"[ARP] There is no such bench. Look at one, or say its number (arp_h9_bench_list).")
		return PLUGIN_HANDLED
	}
	num = g_BNum[b]
	if(g_BShip[b])
	{
		if(!ship_lost(b,"an admin took a bench away"))
		{
			console_print(id,"[ARP] The ship's books cannot be asked now.")
			return PLUGIN_HANDLED
		}
	}
	else if(g_Books != BOOKS_CENTRAL)
		row_del(num)
	else if(!central_ask(id,num,"",none,-1))
	{
		console_print(id,"[ARP] HAVOC 9's server cannot be asked now.")
		return PLUGIN_HANDLED
	}
	if(g_BOwner[b][0])
		console_print(id,"[ARP] It was the bench of %s, who does not get the item back (arp_createitems gives one).",g_BName[b])
	bench_off(b)
	console_print(id,"[ARP] Bench %d is gone.",num)
	told(id,"removed",num)

	return PLUGIN_HANDLED
}

public CmdTurn(id,level,cid)
{
	if(!ARP_CmdAccess(id,cid,1) || !id)
		return PLUGIN_HANDLED
	new text[12],Float:none[3]
	read_argv(1,text,charsmax(text))
	new b = text[0] ? by_num(str_to_num(text)) : aimed(id)
	if(b < 0)
	{
		console_print(id,"[ARP] There is no such bench. Look at one, or say its number (arp_h9_bench_list).")
		return PLUGIN_HANDLED
	}
	new yaw = turn_to(id,b,true)
	if(yaw < 0)
		console_print(id,"[ARP] There is no room to turn it there, or you do not see it.")
	else if(g_BShip[b])
	{
		g_BYaw[b] = yaw
		ent_stand(b)
		ship_turned(b)
	}
	else if(g_Books == BOOKS_CENTRAL)
	{
		if(!central_ask(id,g_BNum[b],"",none,yaw))
			console_print(id,"[ARP] HAVOC 9's server cannot be asked now.")
	}
	else
	{
		g_BYaw[b] = yaw
		ent_stand(b)
		row_turn(b)
	}
	if(yaw >= 0)
		told(id,"turned",g_BNum[b])

	return PLUGIN_HANDLED
}

public CmdList(id,level,cid)
{
	if(!ARP_CmdAccess(id,cid,1))
		return PLUGIN_HANDLED
	for(new b;b < BENCHES;b++)
		if(g_BOn[b])
			console_print(id,"%d  %s  at %.0f %.0f %.0f, %d degrees, kind %s, health %d of 100%s%s",g_BNum[b],g_BOwner[b][0] ? g_BName[b] : "(the server's)",g_BAt[b][0],g_BAt[b][1],g_BAt[b][2],g_BYaw[b],g_BKind[b],whole(b),g_BEnt[b] ? "" : ", NOT STANDING",g_BShip[b] ? ", aboard a ship (its books keep it)" : "")
	console_print(id,"[ARP] %d benches on the map and %d aboard ships here; the map's are kept %s",benches(),benches_all() - benches(),g_Books == BOOKS_CENTRAL ? "by HAVOC 9's server" : g_Books == BOOKS_LOCAL ? "in this server's database" : "(not known yet)")

	return PLUGIN_HANDLED
}

told(id,const what[],num)
{
	new name[33] = "console"
	if(id)
		get_user_name(id,name,charsmax(name))
	ARP_Log("Crafting on %s: ^"%s^" %s bench %d",g_Map,name,what,num)
}

// ---------------------------------------------------------------------------------------------------------------------- where they are kept

// Decided once a map, as ARP_H9Factions does: H9Central_State 0 not used on this server, 1 used, 2 not known yet
public BooksTick()
{
	static since,next
	new now = get_systime(),what
	if(!on())
		return
	if(!since)
		since = now
	if(g_Books == BOOKS_WAIT)
	{
		if(central_begin("H9Central_State"))
			what = callfunc_end()
		// ARP_H9Central decides within its CONNECT_WAIT (150 s) while h9_presence is still reaching havoc9.org
		if(what == 2 && now - since < 200)
			return
		g_Books = what == 1 ? BOOKS_CENTRAL : BOOKS_LOCAL
		if(g_Books == BOOKS_LOCAL)
			rows_read()
	}

	// a minute apart: what other servers put up and packed up
	if(g_Books == BOOKS_CENTRAL && now >= next)
	{
		next = now + 60
		if(central_begin("H9Central_Benches"))
			callfunc_end()
	}

	// one the map took away (a reset) stands again
	for(new b;b < BENCHES;b++)
		if(g_BOn[b] && (!g_BEnt[b] || !pev_valid(g_BEnt[b]) || pev(g_BEnt[b],pev_iuser2) != BN_MAGIC))
		{
			g_BEnt[b] = 0
			ent_make(b)
		}
}

// ---- this server's database

rows_read()
{
	new err[160],code,Handle:conn,Handle:q,Float:at[3],kind[16],owner[36],name[33],map[80],Handle:sql = ARP_SqlHandle()
	if(sql == Empty_Handle || (conn = SQL_Connect(sql,code,err,charsmax(err))) == Empty_Handle)
	{
		log_amx("[ARP] crafting: no database, so no bench is kept: %s",err)
		return
	}

	q = SQL_PrepareQuery(conn,"CREATE TABLE IF NOT EXISTS arp_h9_benches (num INTEGER NOT NULL,map VARCHAR(64) NOT NULL,x INTEGER NOT NULL,y INTEGER NOT NULL,z INTEGER NOT NULL,yaw INTEGER NOT NULL,kind VARCHAR(16) NOT NULL,owner VARCHAR(36) NOT NULL,name VARCHAR(80) NOT NULL,PRIMARY KEY(num))")
	if(!SQL_Execute(q))
	{
		SQL_QueryError(q,err,charsmax(err))
		log_amx("[ARP] crafting: the table of the benches cannot be made: %s",err)
	}
	SQL_FreeHandle(q)

	q = SQL_PrepareQuery(conn,"SELECT MAX(num) FROM arp_h9_benches")
	if(SQL_Execute(q) && SQL_NumResults(q) && !SQL_IsNull(q,0))
		g_NextNum = SQL_ReadResult(q,0) + 1
	SQL_FreeHandle(q)

	SQL_QuoteString(Empty_Handle,map,charsmax(map),g_Map)
	q = SQL_PrepareQuery(conn,"SELECT num,x,y,z,yaw,kind,owner,name FROM arp_h9_benches WHERE map='%s' ORDER BY num",map)
	if(SQL_Execute(q))
		while(SQL_MoreResults(q))
		{
			for(new i;i < 3;i++)
				at[i] = float(SQL_ReadResult(q,1 + i))
			SQL_ReadResult(q,5,kind,charsmax(kind))
			SQL_ReadResult(q,6,owner,charsmax(owner))
			SQL_ReadResult(q,7,name,charsmax(name))
			bench_new(SQL_ReadResult(q,0),at,SQL_ReadResult(q,4),kind,owner,name)
			SQL_NextRow(q)
		}
	else
	{
		SQL_QueryError(q,err,charsmax(err))
		log_amx("[ARP] crafting: the benches cannot be read: %s",err)
	}
	SQL_FreeHandle(q)
	SQL_FreeHandle(conn)
	log_amx("[ARP] crafting: %d benches on %s",benches(),g_Map)
}

row_add(b)
{
	if(b < 0)
		return
	new query[400],map[80],name[80],owner[80]
	SQL_QuoteString(Empty_Handle,map,charsmax(map),g_Map)
	SQL_QuoteString(Empty_Handle,name,charsmax(name),g_BName[b])
	SQL_QuoteString(Empty_Handle,owner,charsmax(owner),g_BOwner[b])
	formatex(query,charsmax(query),"INSERT INTO arp_h9_benches (num,map,x,y,z,yaw,kind,owner,name) VALUES (%d,'%s',%d,%d,%d,%d,'%s','%s','%s')",
		g_BNum[b],map,floatround(g_BAt[b][0]),floatround(g_BAt[b][1]),floatround(g_BAt[b][2]),g_BYaw[b],g_BKind[b],owner,name)
	ARP_CleverQuery(ARP_SqlHandle(),"RowDone",query)
}

row_del(num)
{
	new query[80]
	formatex(query,charsmax(query),"DELETE FROM arp_h9_benches WHERE num=%d",num)
	ARP_CleverQuery(ARP_SqlHandle(),"RowDone",query)
}

row_turn(b)
{
	new query[96]
	formatex(query,charsmax(query),"UPDATE arp_h9_benches SET yaw=%d WHERE num=%d",g_BYaw[b],g_BNum[b])
	ARP_CleverQuery(ARP_SqlHandle(),"RowDone",query)
}

public RowDone(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
	if(failstate != TQUERY_SUCCESS)
		log_amx("[ARP] crafting: a bench was not written: %s",error)

// ---- HAVOC 9's (ARP_H9Central)

// What a player does, with his save (H9Central_Op; h9web arpbenches.js). The answer comes to H9Craft_Answer
op(id,what,const fmt[],any:...)
{
	static json[190]
	new len = formatex(json,charsmax(json),"^"do^":^"bench^",")
	vformat(json[len],charsmax(json) - len,fmt,4)
	if(!central_begin("H9Central_Op"))
		return 0
	callfunc_push_int(id)
	callfunc_push_str(json,false)
	if(callfunc_end() != 1)
		return 0
	g_Waiting[id] = what

	return 1
}

// An admin's: num 0 puts one up, else that one is turned to yaw, or goes (yaw -1)
central_ask(id,num,const kind[],const Float:at[3],yaw)
{
	if(!central_begin("H9Central_BenchSet"))
		return 0
	callfunc_push_int(num)
	callfunc_push_str(kind,false)
	callfunc_push_int(floatround(at[0]))
	callfunc_push_int(floatround(at[1]))
	callfunc_push_int(floatround(at[2]))
	callfunc_push_int(yaw)
	g_Asker = id

	return callfunc_end()
}

// The list of this map comes in: H9Craft_BenchBegin, each bench, H9Craft_BenchEnd
public H9Craft_BenchBegin()
	for(new b;b < BENCHES;b++)
		g_BSeen[b] = false

public H9Craft_BenchAdd(num,x,y,z,yaw,const kind[],const owner[],const name[])
{
	if(g_Books != BOOKS_CENTRAL)
		return
	new b = by_num(num),Float:at[3]
	if(b >= 0)
	{
		g_BSeen[b] = true
		// turned on another server, or the answer to his own turn
		if(g_BYaw[b] != turned(float(yaw)))
		{
			g_BYaw[b] = turned(float(yaw))
			ent_stand(b)
		}
		return
	}
	at[0] = float(x)
	at[1] = float(y)
	at[2] = float(z)
	bench_new(num,at,turned(float(yaw)),kind,owner,name)
}

public H9Craft_BenchEnd()
	for(new b;b < BENCHES;b++)
		if(g_BOn[b] && !g_BSeen[b] && !g_BShip[b] && g_Books == BOOKS_CENTRAL)
			bench_off(b)

// His character was loaded again or let go before an answer came: what the database has is what he has
public H9Craft_Forget(id)
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Waiting[id] = ASK_NONE

// An admin's bench (arp_h9_bench_add, arp_h9_bench_remove) was not written: num 0 a new one
public H9Craft_SetAnswer(ok,num,const why[])
	if(!ok && g_Asker && is_user_connected(g_Asker))
		client_print(g_Asker,print_console,"[ARP] That was not done: %s",why)

// What became of what he asked for; num is the bench
public H9Craft_Answer(id,ok,num,const message[])
{
	if(id < 1 || id > MAX_PLAYERS || !g_Waiting[id])
		return
	new what = g_Waiting[id],thing = g_KItem[g_WaitKind[id]],had = ARP_GetUserItemNum(id,thing)
	g_Waiting[id] = ASK_NONE

	if(!ok)
	{
		// refused: what he had stays his
		if(what != ASK_TURN)
		{
			ARP_SetUserItemNum(id,thing,what == ASK_PUT ? had + 1 : max(had - 1,0))
			ARP_SaveUser(id)
		}
		ARP_ClientPrint(id,"%s",message)
	}
	else if(what == ASK_PUT)
		stands(id)
	else if(what == ASK_TAKE)
	{
		new b = by_num(num)
		if(b >= 0)
			bench_off(b)
		ARP_ClientPrint(id,"You packed your bench up.")
	}

	// the list as it is now
	if(central_begin("H9Central_Benches"))
		callfunc_end()
}
