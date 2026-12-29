#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Siege>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Cloak>
#define ARPVGUI_PAGED
#include <ApolloRP_VGui>
#include <ApolloRP_H9Ctx>

#pragma dynamic 32768

// H9: ARP_H9Guards -- the faction guards and hunters that msscript's soldiers are (arp_h9_guards 1; msscript\src\plugin\guards.cpp, scripts\h9\soldier.script; docs\ARP_GUARDS.txt).
//
// THE POSTS. Each recruiting office of the map gets arp_h9_guards_auto guards (0: none), standing beside the recruiter where there is room, facing as he does. A map's
// configs\arp\maps\<map>\guards.ini adds posts and takes automatic ones away:
//     post <x> <y> <z> <yaw> [town <key>] [side msr|ins|pro|neutral|<faction number>] [count <1-4>] [model <player model>] [gun <weapon>]
//         [name "<text>"]                                                                  a post: a standing player's origin and the way it faces
//     nopost <x> <y> <z> <radius>                                                          no automatic post within the radius of the point
//     noauto                                                                               no automatic posts on this map
// A ; or // starts a comment. A post serves a side: the one its line pins, else the office's (ARP_NPCs H9_OfficeSide: under arp_h9_holder_recruit the town's holder),
// else the holder of the town it stands in (its town word, else the zone box of the point: ARP_SiegeDoors SD_TownAtPoint). A post of no side has no guards. When a town
// changes hands (ARP_H9_TownChanged) the posts are looked at again, and a post's guards take the new side and its model. A guard wears a model of its side: a player-made
// faction's model (ARP_H9Factions), else one of arp_h9_models_msr, _ins or _pro (ARP_ForceModel's lists).
// A post's own words: model <name> (a folder of models\player, or a path to a .mdl) dresses its guards in that model whatever their side; gun <weapon> (TS's number,
// or the name of its p_ model: m60, mininglaser) puts that gun in their hands first, held as it is held (the M60's two-handed stance), ahead of their side's
// loadout. msscript reads those words from guards.ini as the map starts and precaches what they name (guards.cpp POST MODELS AND POST GUNS).
// name "<text>" (in quotes, spaces allowed, up to 31 characters) is what its guards are called on the look-at plaque, in place of their side's ("Guard" for a neutral
// post): the Mineral Trader's guard is a "Proletarian Miner" (guards.cpp POST NAMES). It is sent last; a post with a name and no gun sends - for its gun, which is none.
// side neutral: a post of no faction (GU_SIDE_NEUTRAL), a personal guard: its guards shoot nobody for his side, his bounty or a war, only whoever hurt one of them
// in the last GU_ANGRY seconds, and the monsters; hurting or killing one is no crime with any side. They guard the salesmen near them as well: whoever hurts one of
// msscript's living salesmen (arp_h9_salesmen; msscript says arp_h9_salesman_hurt <npc> <player>) within GU_WARD of a neutral post is its guards' foe as long.
//
// WHOM THEY SHOOT (arp_h9_guard_foes, for msscript, every half second: "side:id,id;side:..."): of another side, the other one of the Republic and the Insurrection, a side
// at war with theirs (ARP_H9Factions' relations), and the side that besieges a town of theirs or whose town they besiege; whoever their side wants on sight (ARP_H9Wanted:
// H9Law_OnSight for the Republic and the Insurrection, four stars or more for a player-made faction), their own people too; and for GU_ANGRY seconds whoever of another side hurt one of
// them (one of their own side who hurts them gets the bounty, not their fire). Never a cloaked player, nor one who is cuffed or in jail. Bots by their side alone, as the faction turrets do. The monsters they fight by msscript's races.
//
// A BLOW ON A GUARD (msscript says arp_h9_guard_hurt <side> <attacker>, arp_h9_guard_killed <side> <x> <y> <z> <killer> <hunted>): a bounty with its side as for hurting or killing one
// of its members (ARP_H9Wanted H9Wanted_GuardBlow).
//
// HUNTERS. tsrp_roambots asks H9Guards_Hunt and H9Guards_HuntEnd when a wave of five-star hunters should be msscript's soldiers (arp_h9_hunters_kind 2, or a share of
// it with 3): they come for the player from out of his sight and go when the hunt ends. H9Guards_HuntLeft counts those still after him (a death, or
// arp_h9_guard_gone <side> <hunted> for one that gave up, takes one off), so that a wave of them can be beaten. 0 back: msscript does not run, or arp_h9_guards is 0; the bots hunt alone.
//
// FACTION AI (arp_h9_factionai 1): the base under all of it. The foe list is kept whenever guards or faction AI are on, and msscript's free faction
// soldiers (scripts\h9\faction_soldier.script: placed by a map or a story, or by msscript_soldier) fight it for their side wherever they are.
// Whoever hurts a member of a side is that side's foe for arp_h9_factionai_help seconds (ARP_H9Wanted tells: H9Guards_MemberHurt), so the
// soldiers help their faction's people. PATROLS (arp_h9_patrols): that many free soldiers for each town, of the side that holds it, walk its
// streets; every arp_h9_patrols_every seconds those that fell are made up (msscript_soldiers_alive), at a citizen's roam spot of the town
// (configs\tsrp_roamspots_<map>.cfg) that no player is near. A spot's town is the one whose zone box holds it (ARP_SiegeDoors); where none does
// (an adventure map, on which ARP_SiegeDoors is paused: adv_space_safeasteroid) it is the spot's district less its last _<number>, when that
// is a town of siege.ini ("hangar_2" is the town hangar).
// PATROLS BY TOWN (arp_h9_patrols_towns 1): each town has its own arp_h9_patrols, of the side that holds it, counted by town
// (msscript_patrols_alive); they walk the roam spots of that town only (msscript_patrol, given the box of the town's spots), never the
// rest of the map. When a town changes hands its patrol walks off and goes once nobody sees it (msscript_patrol_end), and the new
// holder's comes at once.
// FOOTING (arp_h9_npc_footing 1, read here and by msscript): no patrol soldier comes at a roam spot in water, and msscript's citizens and
// soldiers neither come nor step into water or off a ledge. arp_h9_npc_spread 1 (read by msscript and tsrp_roambots): the citizens are dealt
// out over the towns evenly.
// ORDERS. The use key (E) on a free soldier of one's own side opens its orders: follow me (it keeps close, and is put behind its leader when he
// gets farther than arp_h9_factionai_follow_far), stay here, walk about, hold fire, engage (msscript_soldier_order). Guards and hunters take no orders.
// With ARP_H9Ctx's menu of the use key on an NPC (arp_h9_ctx_npc 1, a game that draws it) the orders are rows of that menu, beside Heal and Shove,
// and a soldier of another side has the menu without them (H9Ctx_NpcPress, ARP_H9CtxBuildNpc); else this plugin's own menu of orders.
//
// The cvars of msscript's half are registered here and read there: arp_h9_guard_range, _chase, _respawn, _damage, _damage_mode, _gunmodel, _gun. The server's
// console: arp_h9_guards_show lists the posts.

#define GU_POSTS 64
#define GU_NOS 32
#define GU_TICK 0.5
#define GU_TICK_TASK 6241
#define GU_START_TASK 6242
#define GU_REFRESH_TASK 6243
#define GU_START 6.0                // seconds after the map's start: ARP_NPCs has placed its NPCs and ARP_Siege its towns
#define GU_ANGRY 20.0               // seconds the guards of a side shoot at whoever hurt one of them
#define GU_ANGRY_SIDES 4
#define GU_BESIDE 56.0              // how far beside a recruiter his guard stands
#define GU_SIDES 24
#define GU_FOES_LEN 1536
#define GU_MAX_COUNT 4
#define GU_SPOTS 1536
#define GU_SPOT_CLEAR 900.0        // a patrol soldier comes where no player is this near
#define GU_PATROL_EACH 4           // patrol soldiers sent in one look
#define GU_TOWNS 16
#define GU_SIDE_NEUTRAL (ARP_H9_SIDE_BASE - 1) // side neutral: a post of no faction (no team, no player-made faction has this number)
#define GU_WARD 600.0               // a neutral post's guards guard the salesmen this near it

new p_On,p_Auto,p_Foes
new g_Posts
new Float:g_PostAt[GU_POSTS][3],Float:g_PostYaw[GU_POSTS],g_PostPin[GU_POSTS],g_PostCount[GU_POSTS],g_PostOffice[GU_POSTS],g_PostTown[GU_POSTS][16],g_PostSide[GU_POSTS]
new g_PostModel[GU_POSTS][48],g_PostGun[GU_POSTS][16] // a post's own model and gun words, "": its side's
new g_PostName[GU_POSTS][32] // a post's own name for its guards (name "<text>"), "": its side's
new g_Nos,Float:g_NoAt[GU_NOS][3],Float:g_NoRadius[GU_NOS]
new bool:g_NoAuto,bool:g_Made,bool:g_WasOn
new g_AngrySide[MAX_PLAYERS + 1][GU_ANGRY_SIDES],Float:g_AngryUntil[MAX_PLAYERS + 1][GU_ANGRY_SIDES]
new g_His[MAX_PLAYERS + 1],bool:g_Spare[MAX_PLAYERS + 1]
new p_FactionAI,p_Help,p_Patrols,p_PatrolsEvery
new g_OrderSoldier[MAX_PLAYERS + 1],g_OrderSide[MAX_PLAYERS + 1],g_OrderLeader[MAX_PLAYERS + 1],bool:g_OrderStay[MAX_PLAYERS + 1],bool:g_OrderEngaged[MAX_PLAYERS + 1]
new bool:g_FoesOn,Float:g_PatrolNext
new g_Spots,Float:g_SpotAt[GU_SPOTS][3],g_SpotTown[GU_SPOTS][16]
new g_HuntKilled[MAX_PLAYERS + 1][2] // of those, the ones killed since H9Guards_Hunt first asked: a wave nobody of was killed was not beaten
new g_HuntLeft[MAX_PLAYERS + 1][2]  // msscript's hunters still after a player, of the Republic [0] and the Insurrection [1]
new p_PatrolsTowns,p_Footing
new g_PatrolSide[GU_TOWNS]          // PATROLS BY TOWN: the side whose patrol each town has, 0: none sent yet

// H9's panels (ApolloRP_VGui): the soldiers' orders are a panel as Apollo RP's other menus are
// ARP_H9Ctx's menu of the use key on a soldier: without that plugin this one loads, and ARP_H9CtxAdd does nothing
public plugin_natives()
	set_native_filter("ARP_H9CtxFilter")

public plugin_precache()
	arpvgui_precache()

public plugin_init()
{
	register_plugin("ARP - H9 Guards","1.0","HAVOC 9")
	arpvgui_init("arpguard")

	// 1: msscript's soldiers guard the recruiting offices and the posts of guards.ini, and may hunt the wanted (arp_h9_hunters_kind). 0: none (stock Apollo RP)
	p_On = register_cvar("arp_h9_guards","0")
	// guards at each recruiting office (1 to 4); 0: only the posts of guards.ini
	p_Auto = register_cvar("arp_h9_guards_auto","1")
	// msscript's half reads these
	register_cvar("arp_h9_guard_range","1200")
	register_cvar("arp_h9_guard_chase","900")
	register_cvar("arp_h9_guard_respawn","300")
	register_cvar("arp_h9_guard_damage","14")
	register_cvar("arp_h9_guard_damage_mode","0")
	register_cvar("arp_h9_guard_gunmodel","1")
	register_cvar("arp_h9_guard_gun","models/p_ak47.mdl")
	p_Foes = register_cvar("arp_h9_guard_foes","",FCVAR_SPONLY)
	// 1: faction AI: the foe list without guards, msscript's free faction soldiers wherever a map or a story puts them, members' attackers as foes. 0: none
	p_FactionAI = register_cvar("arp_h9_factionai","0")
	// seconds whoever hurt a member of a side stays its foe
	p_Help = register_cvar("arp_h9_factionai_help","20")
	// free soldiers of the holder's side walking each town (needs arp_h9_factionai); 0: none
	p_Patrols = register_cvar("arp_h9_patrols","0")
	p_PatrolsEvery = register_cvar("arp_h9_patrols_every","60")
	// 1: each town's patrol is its own, of the side that holds it, keeps to that town and walks off when the town changes hands. 0: one count a side, anywhere
	p_PatrolsTowns = register_cvar("arp_h9_patrols_towns","0")
	// 1: msscript's citizens and soldiers do not come at a spot in water, nor step into water or off a ledge (msscript reads it), nor do the roam bots come in water. 0: none of it
	p_Footing = register_cvar("arp_h9_npc_footing","0")
	// 1: msscript's citizens and the roam citizens of tsrp_roambots are dealt out over the towns evenly (both read it). 0: as the spots fall
	register_cvar("arp_h9_npc_spread","0")
	// citizens on foot of msscript walking the map's roam spots, talking and running from fights (msscript civilians.cpp reads it); 0: none
	register_cvar("arp_h9_civilians","0")
	// how far a free soldier that follows may fall behind before it is put behind its leader (msscript reads it)
	register_cvar("arp_h9_factionai_follow_far","800")
	// 1: a free soldier that holds its fire fights back at a foe who hurt it, or hurt the player who told it to hold, for 15 seconds (msscript reads it)
	register_cvar("arp_h9_factionai_defend","0")
	register_srvcmd("arp_h9_soldier_used","CmdSoldierUsed")

	register_srvcmd("arp_h9_guard_hurt","CmdHurt")
	register_srvcmd("arp_h9_guard_killed","CmdKilled")
	register_srvcmd("arp_h9_guard_gone","CmdGone")
	register_srvcmd("arp_h9_salesman_hurt","CmdSalesmanHurt")
	register_srvcmd("arp_h9_guards_show","CmdShow")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Guards","1.0","HAVOC 9","Faction guards and hunters of msscript")

public ARP_Error(const Reason[])
	pause("d")

public plugin_cfg()
{
	set_task(GU_START,"Start",GU_START_TASK)
	set_task(GU_TICK,"Tick",GU_TICK_TASK,_,_,"b")
}

public client_putinserver(id)
{
	angry_clear(id)
	g_HuntLeft[id][0] = g_HuntLeft[id][1] = g_HuntKilled[id][0] = g_HuntKilled[id][1] = 0
}

public client_disconnected(id)
{
	angry_clear(id)
	g_HuntLeft[id][0] = g_HuntLeft[id][1] = g_HuntKilled[id][0] = g_HuntKilled[id][1] = 0
}

// ---------------------------------------------------------------------------------------------------------------------- the other plugins

bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),temp[2],status[16]
	if(plugin < 0)
		return false
	get_plugin(plugin,temp,1,temp,1,temp,1,temp,1,status,15)

	return equal(status,"running") || equal(status,"debug")
}

bool:msscript_here()
	return get_cvar_pointer("msscript_mutants") != 0

call2(const func[],const file[],a,b)
{
	if(!runs(file) || callfunc_begin(func,file) != 1)
		return 0
	callfunc_push_int(a)
	callfunc_push_int(b)

	return callfunc_end()
}

call3(const func[],const file[],a,b,c)
{
	if(!runs(file) || callfunc_begin(func,file) != 1)
		return 0
	callfunc_push_int(a)
	callfunc_push_int(b)
	callfunc_push_int(c)

	return callfunc_end()
}

// the side a player stands on, as the faction turrets judge it (ARP_H9Turrets H9Turret_Side); without that plugin ARP_H9_SideOf, a bot's team field
side_of(id)
{
	new side
	if(runs("ARP_H9Turrets.amxx") && callfunc_begin("H9Turret_Side","ARP_H9Turrets.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_int(0)
		side = callfunc_end()
	}
	if(!side)
		side = ARP_H9_SideOf(id)
	if(!side && is_user_bot(id))
		side = pev(id,pev_team)

	return side
}

// the recruiting office's side now (ARP_NPCs); 0: Ent is no office
office_side(ent)
{
	if(!runs("ARP_NPCs.amxx") || callfunc_begin("H9_OfficeSide","ARP_NPCs.amxx") != 1)
		return 0
	callfunc_push_int(ent)

	return callfunc_end()
}

// the town whose zone box holds the point (ARP_SiegeDoors); 0: none
town_at_point(const Float:at[3],key[],len)
{
	key[0] = 0
	if(!runs("ARP_SiegeDoors.amxx") || callfunc_begin("SD_TownAtPoint","ARP_SiegeDoors.amxx") != 1)
		return 0
	callfunc_push_float(at[0])
	callfunc_push_float(at[1])
	callfunc_push_float(at[2])
	callfunc_push_array(key,len + 1,true)
	callfunc_push_int(len)

	return callfunc_end()
}

// ---------------------------------------------------------------------------------------------------------------------- the posts

public Start()
{
	posts_load()
	spots_load()
	g_Made = true
	if(get_pcvar_num(p_On) && msscript_here())
	{
		for(new i;i < g_Posts;i++)
			post_send(i)
		g_WasOn = true
	}
}

// the first word of text, taken off it
bool:next_word(text[],word[],wlen)
{
	new right[192]
	trim(text)
	strtok(text,word,wlen,right,191,' ',1)
	copy(text,191,right)

	return word[0] != 0
}

// the first word of text, or all that its quotes hold when it starts with one (name "Proletarian Miner"), taken off it
bool:next_quoted(text[],word[],wlen)
{
	trim(text)
	if(text[0] != '^"')
		return next_word(text,word,wlen)

	new close = contain(text[1],"^"")
	if(close == -1)
	{
		copy(word,wlen,text[1])
		text[0] = 0
	}
	else
	{
		copy(word,min(wlen,close),text[1])
		copy(text,191,text[close + 2])
	}
	trim(word)

	return word[0] != 0
}

side_word(const word[])
{
	if(equali(word,"msr"))
		return ARP_H9_TEAM_MSR
	if(equali(word,"ins"))
		return ARP_H9_TEAM_INSURRECTION
	if(equali(word,"pro"))
		return ARP_H9_TEAM_PROLETARIAN
	if(equali(word,"neutral"))
		return GU_SIDE_NEUTRAL
	new num = str_to_num(word)

	return num > 0 ? ARP_H9_SIDE_BASE + num : 0
}

posts_load()
{
	g_Posts = 0
	g_Nos = 0
	g_NoAuto = false

	new file = ARP_FileOpen("guards.ini","r")
	if(file)
	{
		new line[192],word[32]
		while(!feof(file))
		{
			line[0] = 0
			fgets(file,line,191)
			replace_all(line,191,"^t"," ")
			trim(line)
			if(!line[0] || line[0] == ';' || (line[0] == '/' && line[1] == '/'))
				continue
			if(!next_word(line,word,31))
				continue

			if(equali(word,"noauto"))
				g_NoAuto = true
			else if(equali(word,"nopost") && g_Nos < GU_NOS)
			{
				for(new k;k < 3;k++)
				{
					next_word(line,word,31)
					g_NoAt[g_Nos][k] = str_to_float(word)
				}
				next_word(line,word,31)
				g_NoRadius[g_Nos] = floatmax(str_to_float(word),1.0)
				g_Nos++
			}
			else if(equali(word,"post") && g_Posts < GU_POSTS)
			{
				new i = g_Posts,Float:at[3]
				for(new k;k < 3;k++)
				{
					next_word(line,word,31)
					at[k] = str_to_float(word)
				}
				next_word(line,word,31)
				g_PostYaw[i] = str_to_float(word)
				g_PostAt[i] = at
				g_PostPin[i] = 0
				g_PostCount[i] = 1
				g_PostOffice[i] = 0
				g_PostTown[i][0] = 0
				g_PostModel[i][0] = 0
				g_PostGun[i][0] = 0
				g_PostName[i][0] = 0
				while(next_word(line,word,31))
				{
					if(equali(word,"town"))
						next_word(line,g_PostTown[i],15)
					else if(equali(word,"model"))
						next_word(line,g_PostModel[i],47)
					else if(equali(word,"gun"))
						next_word(line,g_PostGun[i],15)
					else if(equali(word,"name"))
					{
						next_quoted(line,g_PostName[i],31)
						replace_all(g_PostName[i],31,";","") // it goes to the server's console in post_send
					}
					else if(equali(word,"side"))
					{
						next_word(line,word,31)
						g_PostPin[i] = side_word(word)
					}
					else if(equali(word,"count"))
					{
						next_word(line,word,31)
						g_PostCount[i] = clamp(str_to_num(word),1,GU_MAX_COUNT)
					}
				}
				if(!g_PostTown[i][0])
					town_at_point(at,g_PostTown[i],15)
				g_Posts++
			}
		}
		fclose(file)
	}

	new count = get_pcvar_num(p_Auto)
	if(!g_NoAuto && count > 0)
		posts_auto(min(count,GU_MAX_COUNT))

	for(new i;i < g_Posts;i++)
		g_PostSide[i] = side_now(i)
}

bool:no_post_at(const Float:at[3])
{
	for(new n;n < g_Nos;n++)
		if(get_distance_f(at,g_NoAt[n]) <= g_NoRadius[n])
			return true

	return false
}

// a place for a standing guard: no wall or body in it, a floor under it, and a clear line from the recruiter to it
bool:place_free(const Float:from[3],const Float:at[3],ignore)
{
	new tr = create_tr2(),bool:ok = true,Float:fraction,Float:below[3]
	engfunc(EngFunc_TraceHull,at,at,DONT_IGNORE_MONSTERS,HULL_HUMAN,ignore,tr)
	if(get_tr2(tr,TR_StartSolid) || get_tr2(tr,TR_AllSolid))
		ok = false
	if(ok)
	{
		engfunc(EngFunc_TraceLine,from,at,IGNORE_MONSTERS,ignore,tr)
		get_tr2(tr,TR_flFraction,fraction)
		ok = fraction >= 1.0
	}
	if(ok)
	{
		below = at
		below[2] -= 72.0
		engfunc(EngFunc_TraceLine,at,below,IGNORE_MONSTERS,ignore,tr)
		get_tr2(tr,TR_flFraction,fraction)
		ok = fraction < 1.0
	}
	free_tr2(tr)

	return ok
}

// a post beside every recruiting office, to his right or else to his left
posts_auto(count)
{
	new ent = -1,Float:org[3],Float:ang[3],Float:at[3],Float:right[2]
	while((ent = engfunc(EngFunc_FindEntityByString,ent,"classname","arp_npc")) > 0 && g_Posts < GU_POSTS)
	{
		if(!office_side(ent))
			continue
		pev(ent,pev_origin,org)
		pev(ent,pev_angles,ang)
		right[0] = floatsin(ang[1],degrees)
		right[1] = -floatcos(ang[1],degrees)

		new bool:found
		for(new s = 1;s >= -1 && !found;s -= 2)
		{
			at[0] = org[0] + right[0] * GU_BESIDE * float(s)
			at[1] = org[1] + right[1] * GU_BESIDE * float(s)
			at[2] = org[2]
			found = place_free(org,at,ent) && !no_post_at(at)
		}
		if(!found)
			continue

		new i = g_Posts++
		g_PostAt[i] = at
		g_PostYaw[i] = ang[1]
		g_PostPin[i] = 0
		g_PostCount[i] = count
		g_PostOffice[i] = ent
		g_PostModel[i][0] = 0
		g_PostGun[i][0] = 0
		g_PostName[i][0] = 0
		town_at_point(at,g_PostTown[i],15)
	}
}

// the side a post serves now; 0: none, it has no guards
side_now(i)
{
	if(g_PostPin[i])
		return g_PostPin[i]
	if(g_PostOffice[i])
	{
		new side = office_side(g_PostOffice[i])
		if(side)
			return side
	}
	if(g_PostTown[i][0] && runs("ARP_Siege.amxx"))
		return ARP_H9_TownHolder(g_PostTown[i])

	return 0
}

// one name of a list of models split by ";"
pick_listed(const list[],out[],len)
{
	new count,name[48],rest[1536],carry[1536]
	copy(rest,charsmax(rest),list)
	while(rest[0])
	{
		strtok(rest,name,47,carry,charsmax(carry),';',1)
		copy(rest,charsmax(rest),carry)
		if(name[0])
			count++
	}
	out[0] = 0
	if(!count)
		return 0

	new want = random(count)
	copy(rest,charsmax(rest),list)
	while(rest[0])
	{
		strtok(rest,name,47,carry,charsmax(carry),';',1)
		copy(rest,charsmax(rest),carry)
		if(name[0] && !want--)
		{
			copy(out,len,name)
			return 1
		}
	}

	return 0
}

// the model a guard of the side wears: "models/player/<name>/<name>.mdl"
model_for(side,out[],len)
{
	new name[48],list[1536]
	if(side > ARP_H9_SIDE_BASE && runs("ARP_H9Factions.amxx") && callfunc_begin("H9Factions_Model","ARP_H9Factions.amxx") == 1)
	{
		callfunc_push_int(side - ARP_H9_SIDE_BASE)
		callfunc_push_array(name,sizeof name,true)
		callfunc_push_int(charsmax(name))
		if(callfunc_end() != 1)
			name[0] = 0
	}
	if(!name[0])
	{
		get_cvar_string(side == ARP_H9_TEAM_MSR ? "arp_h9_models_msr" : side == ARP_H9_TEAM_INSURRECTION ? "arp_h9_models_ins" : "arp_h9_models_pro",list,charsmax(list))
		pick_listed(list,name,47)
	}
	if(!name[0])
		copy(name,47,side == ARP_H9_TEAM_MSR ? "RepuTengu" : side == ARP_H9_TEAM_INSURRECTION ? "ins_prole_helm" : "proletarian")

	formatex(out,len,"models/player/%s/%s.mdl",name,name)
}

post_send(i)
{
	if(!g_PostSide[i])
	{
		server_cmd("msscript_guard_post %d off",i + 1)
		return
	}

	new model[96]
	if(!g_PostModel[i][0])
		model_for(g_PostSide[i],model,95)
	else if(contain(g_PostModel[i],".mdl") != -1)
		copy(model,95,g_PostModel[i])
	else
		formatex(model,95,"models/player/%s/%s.mdl",g_PostModel[i],g_PostModel[i]) // as msscript precached it
	// the gun and the name last, and only when the post has them: msscript's older builds read no more than the count, or the gun. A name with no gun
	// sends - for the gun, which msscript reads as none (guards.cpp GunWord)
	if(g_PostName[i][0])
		server_cmd("msscript_guard_post %d %.0f %.0f %.0f %.0f %d ^"%s^" %d %s ^"%s^"",i + 1,g_PostAt[i][0],g_PostAt[i][1],g_PostAt[i][2],g_PostYaw[i],g_PostSide[i],model,
			g_PostCount[i],g_PostGun[i][0] ? g_PostGun[i] : "-",g_PostName[i])
	else
		server_cmd("msscript_guard_post %d %.0f %.0f %.0f %.0f %d ^"%s^" %d%s%s",i + 1,g_PostAt[i][0],g_PostAt[i][1],g_PostAt[i][2],g_PostYaw[i],g_PostSide[i],model,g_PostCount[i],
			g_PostGun[i][0] ? " " : "",g_PostGun[i])
}

public ARP_H9_TownChanged(const town[],oldfaction,newfaction,claimant)
{
	remove_task(GU_REFRESH_TASK)
	set_task(0.5,"Refresh",GU_REFRESH_TASK)
	if(get_pcvar_num(p_PatrolsTowns))
		g_PatrolNext = 0.0 // PATROLS BY TOWN: the new holder's patrol at the next look
}

// the posts whose side changed: their guards take the new side and its model
public Refresh()
{
	if(!g_Made)
		return

	new bool:on = get_pcvar_num(p_On) && msscript_here()
	for(new i,side;i < g_Posts;i++)
	{
		side = side_now(i)
		if(side == g_PostSide[i])
			continue
		g_PostSide[i] = side
		if(on)
			post_send(i)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- whom they shoot

angry_clear(id)
{
	for(new s;s < GU_ANGRY_SIDES;s++)
	{
		g_AngrySide[id][s] = 0
		g_AngryUntil[id][s] = 0.0
	}
}

// he is the side's foe for so many seconds from now (never less than he already is)
angry_mark(id,side,Float:secs)
{
	new oldest,Float:until = get_gametime() + secs
	for(new s;s < GU_ANGRY_SIDES;s++)
	{
		if(g_AngrySide[id][s] == side)
		{
			oldest = s
			break
		}
		if(g_AngryUntil[id][s] < g_AngryUntil[id][oldest])
			oldest = s
	}
	if(g_AngrySide[id][oldest] == side && g_AngryUntil[id][oldest] > until)
		return
	g_AngrySide[id][oldest] = side
	g_AngryUntil[id][oldest] = until
}

bool:angry(id,side)
{
	for(new s;s < GU_ANGRY_SIDES;s++)
		if(g_AngrySide[id][s] == side && get_gametime() < g_AngryUntil[id][s])
			return true

	return false
}

// one of the two sides of a siege against the other
bool:siege_foes(side,his)
{
	if(!runs("ARP_Siege.amxx"))
		return false

	new key[16],count = ARP_H9_TownCount(),holder,attacker
	for(new t;t < count;t++)
	{
		ARP_H9_TownKey(t,key,15)
		if(!ARP_H9_SiegeOn(key))
			continue
		holder = ARP_H9_TownHolder(key)
		attacker = ARP_H9_SiegeAttacker(key)
		if((holder == side && attacker == his) || (holder == his && attacker == side))
			return true
	}

	return false
}

bool:foe(side,id)
{
	if(!is_user_alive(id) || g_Spare[id])
		return false
	// a post of no faction: only whoever hurt one of its guards
	if(side == GU_SIDE_NEUTRAL)
		return angry(id,side)

	new his = g_His[id]
	if(his != side && his > 0)
	{
		if((side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION) && (his == ARP_H9_TEAM_MSR || his == ARP_H9_TEAM_INSURRECTION))
			return true
		if(ARP_H9_Relation(side,his) == H9_REL_WAR || siege_foes(side,his))
			return true
	}
	// a blow from one of their own side (a stray round, a blast in a fight beside them) makes nobody their foe: only their bounty does, below
	if(his != side && angry(id,side))
		return true
	if(is_user_bot(id))
		return false
	if(side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION)
		return call2("H9Law_OnSight","ARP_H9Wanted.amxx",id,side) > 0
	if(side > ARP_H9_SIDE_BASE)
		return call2("H9Wanted_StarsFor","ARP_H9Wanted.amxx",id,side) >= 4

	return false
}

add_side(sides[],&count,side)
{
	if(side <= 0 || count >= GU_SIDES)
		return
	for(new i;i < count;i++)
		if(sides[i] == side)
			return
	sides[count++] = side
}

publish_foes()
{
	new sides[GU_SIDES],count
	add_side(sides,count,ARP_H9_TEAM_MSR)
	add_side(sides,count,ARP_H9_TEAM_INSURRECTION)
	for(new i;i < g_Posts;i++)
		add_side(sides,count,g_PostSide[i])
	if(get_pcvar_num(p_FactionAI) && runs("ARP_Siege.amxx"))
	{
		new key[16],towns = ARP_H9_TownCount()
		for(new t;t < towns;t++)
		{
			ARP_H9_TownKey(t,key,15)
			add_side(sides,count,ARP_H9_TownHolder(key))
		}
		add_side(sides,count,ARP_H9_TEAM_PROLETARIAN)
	}

	new players = get_maxplayers()
	for(new id = 1;id <= players;id++)
	{
		g_His[id] = 0
		g_Spare[id] = true
		if(!is_user_alive(id))
			continue
		g_His[id] = side_of(id)
		g_Spare[id] = (!is_user_bot(id) && h9_cloaked(id)) || call2("H9Law_Restrained","ARP_H9Wanted.amxx",id,0) > 0
	}

	new out[GU_FOES_LEN],len
	for(new s;s < count;s++)
	{
		len += formatex(out[len],charsmax(out) - len,"%s%d:",len ? ";" : "",sides[s])
		new bool:first = true
		for(new id = 1;id <= players && len < charsmax(out) - 8;id++)
			if(foe(sides[s],id))
			{
				len += formatex(out[len],charsmax(out) - len,"%s%d",first ? "" : ",",id)
				first = false
			}
	}
	set_pcvar_string(p_Foes,out)
}

public Tick()
{
	new bool:ms = msscript_here(),bool:on = ms && get_pcvar_num(p_On) != 0,bool:fai = ms && get_pcvar_num(p_FactionAI) != 0
	if(on && !g_WasOn && g_Made)
		for(new i;i < g_Posts;i++)
			post_send(i)
	g_WasOn = on
	if(!on && !fai)
	{
		if(g_FoesOn)
			set_pcvar_string(p_Foes,"")
		g_FoesOn = false
		return
	}
	g_FoesOn = true
	publish_foes()
	if(fai && g_Made)
		patrols_tick()
}

// ---------------------------------------------------------------------------------------------------------------------- faction AI

// msscript: a player pressed the use key on a free soldier. arp_h9_soldier_used <soldier> <player> <side> <leader> <staying> <engaged>
public CmdSoldierUsed()
{
	new arg[16],a[6]
	for(new i;i < 6;i++)
	{
		read_argv(i + 1,arg,15)
		a[i] = str_to_num(arg)
	}
	new id = a[1]
	if(!get_pcvar_num(p_FactionAI) || id < 1 || id > MAX_PLAYERS || !is_user_alive(id) || is_user_bot(id) || a[0] <= get_maxplayers() || !pev_valid(a[0]))
		return PLUGIN_HANDLED
	g_OrderSoldier[id] = a[0]
	g_OrderSide[id] = a[2]
	g_OrderLeader[id] = a[3]
	g_OrderStay[id] = a[4] != 0
	g_OrderEngaged[id] = a[5] != 0
	// ARP_H9Ctx's menu of the use key on an NPC: the orders are its rows (ARP_H9CtxBuildNpc)
	if(ctx_npc(id,a[0]))
		return PLUGIN_HANDLED
	if(side_of(id) != a[2])
	{
		ARP_ClientPrint(id,"This soldier takes no orders from you.")
		return PLUGIN_HANDLED
	}
	orders_show(id)

	return PLUGIN_HANDLED
}

// ARP_H9Ctx (callfunc, a plugin that can run): its menu of the use key on this NPC is up. 0: it is not there, or the player's game does not draw it
ctx_npc(id,npc)
{
	new pid = find_plugin_byfile("ARP_H9Ctx.amxx")
	if(pid < 0)
		return 0
	new fid = get_func_id("H9Ctx_NpcPress",pid)
	if(fid < 0 || callfunc_begin_i(fid,pid) != 1)
		return 0
	callfunc_push_int(id)
	callfunc_push_int(npc)
	callfunc_push_int(0)
	callfunc_push_int(0)
	return callfunc_end() == 1
}

// ARP_H9Ctx builds its menu of an NPC: on the free soldier last pressed, of the player's own side, its orders
public ARP_H9CtxBuildNpc(id,npc)
{
	if(id < 1 || id > MAX_PLAYERS || npc != g_OrderSoldier[id] || !get_pcvar_num(p_FactionAI) || !pev_valid(npc) || side_of(id) != g_OrderSide[id] || pev(npc,pev_team) != g_OrderSide[id])
		return
	ARP_H9CtxAdd(g_OrderLeader[id] == id ? "Stop following me" : "Follow me","CtxOrderFollow")
	ARP_H9CtxAdd(g_OrderStay[id] ? "Walk about" : "Stay here","CtxOrderStay")
	ARP_H9CtxAdd(g_OrderEngaged[id] ? "Hold fire" : "Engage the enemy","CtxOrderEngage")
}

public CtxOrderFollow(id,npc)
	order_give(id,1)

public CtxOrderStay(id,npc)
	order_give(id,2)

public CtxOrderEngage(id,npc)
	order_give(id,3)

orders_show(id)
{
	new menu = menu_create("Soldier: your orders","OrdersPick")
	menu_additem(menu,g_OrderLeader[id] == id ? "Stop following me" : "Follow me","1")
	menu_additem(menu,g_OrderStay[id] ? "Walk about" : "Stay here","2")
	menu_additem(menu,g_OrderEngaged[id] ? "Hold fire" : "Engage the enemy","3")
	menu_setprop(menu,MPROP_EXITNAME,"Close")
	arpvgui_menu_display(id,menu,"arpguard.orders","Soldier: your orders","OrdersPick")
}

public OrdersPick(id,menu,item)
{
	if(item < 0)
	{
		menu_destroy(menu)
		return PLUGIN_HANDLED
	}
	new info[4],name[2],access,cb
	menu_item_getinfo(menu,item,access,info,3,name,1,cb)
	menu_destroy(menu)
	order_give(id,str_to_num(info))

	return PLUGIN_HANDLED
}

// an order to the soldier last pressed: 1 follow me or stop, 2 stay here or walk about, 3 engage or hold fire. What it now does is kept, for the labels of the next menu
order_give(id,which)
{
	new soldier = g_OrderSoldier[id],order[12]
	if(!is_user_alive(id) || soldier <= get_maxplayers() || !pev_valid(soldier) || pev(soldier,pev_team) != g_OrderSide[id] || side_of(id) != g_OrderSide[id])
		return
	switch(which)
	{
		case 1: copy(order,11,g_OrderLeader[id] == id ? "free" : "follow")
		case 2: copy(order,11,g_OrderStay[id] ? "free" : "stay")
		case 3: copy(order,11,g_OrderEngaged[id] ? "disengage" : "engage")
		default: return
	}
	server_cmd("msscript_soldier_order %d %s %d",soldier,order,id)
	ARP_ClientPrint(id,"The soldier: %s.",equal(order,"follow") ? "I follow you" : equal(order,"stay") ? "I hold here" : equal(order,"free") ? "I go about my rounds" : equal(order,"disengage") ? "holding fire" : "engaging")
	if(equal(order,"free"))
	{
		g_OrderLeader[id] = 0
		g_OrderStay[id] = false
	}
	else if(equal(order,"follow"))
	{
		g_OrderLeader[id] = id
		g_OrderStay[id] = false
	}
	else if(equal(order,"stay"))
	{
		g_OrderStay[id] = true
		g_OrderLeader[id] = 0
	}
	else
		g_OrderEngaged[id] = equal(order,"engage") != 0
}

// ARP_H9Wanted (callfunc): a member of a side was hurt by somebody of another; with faction AI he is the side's foe a while
public H9Guards_MemberHurt(id,by)
{
	if(!get_pcvar_num(p_FactionAI) || id < 1 || id > MAX_PLAYERS || by < 1 || by > MAX_PLAYERS || by == id || !is_user_connected(id) || !is_user_connected(by))
		return 0

	new side = side_of(id)
	if(side <= 0 || side == side_of(by))
		return 0
	angry_mark(by,side,float(max(get_pcvar_num(p_Help),0)))

	return 1
}

// the town a district of the roam spots names: its name less the last _<number>, when that is a town of siege.ini; 0: none
town_of_district(const district[],key[],len)
{
	key[0] = 0
	new cut = -1
	for(new i;district[i];i++)
		if(district[i] == '_')
			cut = i
	if(cut < 1 || !district[cut + 1] || !runs("ARP_Siege.amxx"))
		return 0
	for(new i = cut + 1;district[i];i++)
		if(!isdigit(district[i]))
			return 0

	new name[16],town[16],towns = ARP_H9_TownCount()
	copy(name,min(cut,15),district)
	for(new t;t < towns;t++)
	{
		ARP_H9_TownKey(t,town,15)
		if(equali(town,name))
		{
			copy(key,len,town)
			return 1
		}
	}

	return 0
}

// the citizens' roam spots of the map (tsrp_roambots' file) and the town each is in
spots_load()
{
	g_Spots = 0
	new map[64],path[160],dir[96]
	get_mapname(map,63)
	get_configsdir(dir,95)
	formatex(path,159,"%s/tsrp_roamspots_%s.cfg",dir,map)
	new file = fopen(path,"r")
	if(!file)
		return

	new line[128],word[16],district[32],x[16],y[16],z[16]
	while(!feof(file) && g_Spots < GU_SPOTS)
	{
		line[0] = 0
		fgets(file,line,127)
		trim(line)
		if(!equal(line,"roamspot ",9))
			continue
		parse(line,word,15,district,31,x,15,y,15,z,15)
		new i = g_Spots
		g_SpotAt[i][0] = str_to_float(x)
		g_SpotAt[i][1] = str_to_float(y)
		g_SpotAt[i][2] = str_to_float(z)
		if(town_at_point(g_SpotAt[i],g_SpotTown[i],15) || town_of_district(district,g_SpotTown[i],15))
			g_Spots++
	}
	fclose(file)
}

// how many free soldiers of the side msscript has (msscript_soldiers_alive: "side:count;side:count")
alive_of(side)
{
	new text[256],part[32],rest[256],num[12]
	get_cvar_string("msscript_soldiers_alive",text,255)
	while(text[0])
	{
		strtok(text,part,31,rest,255,';',1)
		copy(text,255,rest)
		new colon = contain(part,":")
		if(colon < 1)
			continue
		copy(num,min(colon,11),part)
		if(str_to_num(num) == side)
			return str_to_num(part[colon + 1])
	}

	return 0
}

// FOOTING: a body standing there (a standing player's origin) would be in water over its knees
bool:spot_wet(const Float:spot[3])
{
	new Float:knee[3]
	knee[0] = spot[0]
	knee[1] = spot[1]
	knee[2] = spot[2] - 12.0
	new contents = engfunc(EngFunc_PointContents,knee)

	return contents == CONTENTS_WATER || contents == CONTENTS_SLIME || contents == CONTENTS_LAVA
}

bool:spot_clear(i)
{
	if(get_pcvar_num(p_Footing) && spot_wet(g_SpotAt[i]))
		return false
	new Float:at[3],players = get_maxplayers()
	for(new id = 1;id <= players;id++)
		if(is_user_alive(id) && !is_user_bot(id))
		{
			pev(id,pev_origin,at)
			if(get_distance_f(at,g_SpotAt[i]) < GU_SPOT_CLEAR)
				return false
		}

	return true
}

// every arp_h9_patrols_every seconds: each side has arp_h9_patrols free soldiers for each town it holds; the missing ones come at clear spots of its towns
patrols_tick()
{
	new want = get_pcvar_num(p_Patrols)
	if(want <= 0 || !g_Spots || !runs("ARP_Siege.amxx") || get_gametime() < g_PatrolNext)
		return
	g_PatrolNext = get_gametime() + float(max(get_pcvar_num(p_PatrolsEvery),10))
	if(get_pcvar_num(p_PatrolsTowns))
	{
		patrols_by_town(want)
		return
	}

	new key[16],towns = min(ARP_H9_TownCount(),16),holder[16],sides[16],wanted[16],nsides
	for(new t;t < towns;t++)
	{
		ARP_H9_TownKey(t,key,15)
		holder[t] = ARP_H9_TownHolder(key)
		new s
		for(s = 0;s < nsides && sides[s] != holder[t];s++) {}
		if(s == nsides)
		{
			sides[nsides] = holder[t]
			wanted[nsides++] = 0
		}
		wanted[s] += want
	}

	new sent,model[96],cand[GU_SPOTS],n
	for(new s;s < nsides && sent < GU_PATROL_EACH;s++)
	{
		new missing = wanted[s] - alive_of(sides[s])
		if(missing <= 0)
			continue
		n = 0
		for(new i;i < g_Spots;i++)
		{
			for(new t;t < towns;t++)
			{
				ARP_H9_TownKey(t,key,15)
				if(holder[t] == sides[s] && equal(key,g_SpotTown[i]))
				{
					cand[n++] = i
					break
				}
			}
		}
		for(new k;k < missing && sent < GU_PATROL_EACH && n > 0;k++)
		{
			new pick = random(n),i = cand[pick]
			cand[pick] = cand[--n]
			if(!spot_clear(i))
			{
				k--
				continue
			}
			model_for(sides[s],model,95)
			server_cmd("msscript_soldier %d %.0f %.0f %.0f 1 ^"%s^"",sides[s],g_SpotAt[i][0],g_SpotAt[i][1],g_SpotAt[i][2],model)
			sent++
		}
	}
}

// PATROLS BY TOWN: the living patrol soldiers of the side in the town (msscript_patrols_alive: "town:side:count;...")
patrol_alive(const key[],side)
{
	new text[512],part[48],rest[512],town[16],num[12],count[12]
	get_cvar_string("msscript_patrols_alive",text,511)
	while(text[0])
	{
		strtok(text,part,47,rest,511,';',1)
		copy(text,511,rest)
		replace_all(part,47,":"," ")
		parse(part,town,15,num,11,count,11)
		if(equal(town,key) && str_to_num(num) == side)
			return str_to_num(count)
	}

	return 0
}

// PATROLS BY TOWN: each town arp_h9_patrols of its holder's, at clear spots of it, given the box of its spots to walk; a town whose holder is not
// the one its patrol is of sends that patrol off
patrols_by_town(want)
{
	new key[16],towns = min(ARP_H9_TownCount(),GU_TOWNS),sent,model[96],cand[GU_SPOTS],n,Float:lo[3],Float:hi[3]
	for(new t;t < towns;t++)
	{
		ARP_H9_TownKey(t,key,15)
		new holder = ARP_H9_TownHolder(key)
		if(g_PatrolSide[t] && g_PatrolSide[t] != holder)
			server_cmd("msscript_patrol_end %s",key)
		g_PatrolSide[t] = holder
		if(holder <= 0 || sent >= GU_PATROL_EACH)
			continue
		new missing = want - patrol_alive(key,holder)
		if(missing <= 0)
			continue
		n = 0
		for(new i;i < g_Spots;i++)
		{
			if(!equal(g_SpotTown[i],key))
				continue
			for(new k;k < 3;k++)
			{
				lo[k] = n ? floatmin(lo[k],g_SpotAt[i][k]) : g_SpotAt[i][k]
				hi[k] = n ? floatmax(hi[k],g_SpotAt[i][k]) : g_SpotAt[i][k]
			}
			cand[n++] = i
		}
		model_for(holder,model,95)
		for(new k;k < missing && sent < GU_PATROL_EACH && n > 0;k++)
		{
			new pick = random(n),i = cand[pick]
			cand[pick] = cand[--n]
			if(!spot_clear(i))
			{
				k--
				continue
			}
			server_cmd("msscript_patrol %s %d %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f ^"%s^"",key,holder,g_SpotAt[i][0],g_SpotAt[i][1],g_SpotAt[i][2],
				lo[0],lo[1],lo[2],hi[0],hi[1],hi[2],model)
			sent++
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------- what msscript says

public CmdHurt()
{
	new arg[16]
	read_argv(1,arg,15)
	new side = str_to_num(arg)
	read_argv(2,arg,15)
	new by = str_to_num(arg)
	if(side > 0 && by >= 1 && by <= MAX_PLAYERS && is_user_connected(by))
	{
		angry_mark(by,side,GU_ANGRY)
		call3("H9Wanted_GuardBlow","ARP_H9Wanted.amxx",by,side,0)
	}

	return PLUGIN_HANDLED
}

public CmdKilled()
{
	new arg[16]
	read_argv(1,arg,15)
	new side = str_to_num(arg)
	read_argv(5,arg,15)
	new by = str_to_num(arg)
	read_argv(6,arg,15)
	hunter_gone(str_to_num(arg),side,true)
	if(side > 0 && by >= 1 && by <= MAX_PLAYERS && is_user_connected(by))
	{
		angry_mark(by,side,GU_ANGRY)
		call3("H9Wanted_GuardBlow","ARP_H9Wanted.amxx",by,side,1)
	}

	return PLUGIN_HANDLED
}

// msscript: a player hurt a living salesman: arp_h9_salesman_hurt <npc> <player>. A neutral post near him takes the player for its guards' foe
public CmdSalesmanHurt()
{
	new arg[16]
	read_argv(1,arg,15)
	new npc = str_to_num(arg)
	read_argv(2,arg,15)
	new by = str_to_num(arg)
	if(by < 1 || by > MAX_PLAYERS || !is_user_connected(by) || npc <= MaxClients || !pev_valid(npc))
		return PLUGIN_HANDLED

	new Float:at[3]
	pev(npc,pev_origin,at)
	for(new i;i < g_Posts;i++)
		if(g_PostSide[i] == GU_SIDE_NEUTRAL && get_distance_f(at,g_PostAt[i]) <= GU_WARD)
		{
			angry_mark(by,GU_SIDE_NEUTRAL,GU_ANGRY)
			break
		}

	return PLUGIN_HANDLED
}

// a hunter gave up without dying: arp_h9_guard_gone <side> <hunted>
public CmdGone()
{
	new arg[16]
	read_argv(1,arg,15)
	new side = str_to_num(arg)
	read_argv(2,arg,15)
	hunter_gone(str_to_num(arg),side)

	return PLUGIN_HANDLED
}

hunter_gone(hunted,side,bool:killed = false)
{
	if(hunted >= 1 && hunted <= MAX_PLAYERS && (side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION) && g_HuntLeft[hunted][side - 1] > 0)
	{
		g_HuntLeft[hunted][side - 1]--
		if(killed)
			g_HuntKilled[hunted][side - 1]++
	}
}

public CmdShow()
{
	server_print("faction guards: %s, %d posts%s",get_pcvar_num(p_On) ? "on" : "off",g_Posts,msscript_here() ? "" : " (msscript does not run)")
	for(new i;i < g_Posts;i++)
		server_print("  %d: %.0f %.0f %.0f yaw %.0f, side %d%s, town %s, %d guard(s)%s%s%s%s%s%s%s%s",i + 1,g_PostAt[i][0],g_PostAt[i][1],g_PostAt[i][2],g_PostYaw[i],
			g_PostSide[i],g_PostPin[i] ? " (pinned)" : "",g_PostTown[i][0] ? g_PostTown[i] : "-",g_PostCount[i],g_PostOffice[i] ? ", beside a recruiting office" : "",
			g_PostModel[i][0] ? ", model " : "",g_PostModel[i],g_PostGun[i][0] ? ", gun " : "",g_PostGun[i],g_PostName[i][0] ? ", name ^"" : "",g_PostName[i],
			g_PostName[i][0] ? "^"" : "")

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- hunters (tsrp_roambots, callfunc)

// count soldiers of the side come for the player out of his sight; 1 when msscript took them, 0: the bots hunt alone
public H9Guards_Hunt(id,side,count)
{
	if(!get_pcvar_num(p_On) || !msscript_here() || id < 1 || id > MAX_PLAYERS || !is_user_alive(id) || side < 1 || count < 1)
		return 0

	new model[96]
	model_for(side,model,95)
	count = min(count,8)
	server_cmd("msscript_hunt %d %d %d ^"%s^"",id,side,count,model)
	if(side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION)
		g_HuntLeft[id][side - 1] += count

	return 1
}

// his hunt is over: msscript's hunters go
public H9Guards_HuntEnd(id,unused)
{
	#pragma unused unused
	if(id < 1 || id > MAX_PLAYERS)
		return 0
	g_HuntLeft[id][0] = g_HuntLeft[id][1] = g_HuntKilled[id][0] = g_HuntKilled[id][1] = 0
	if(!msscript_here())
		return 0
	server_cmd("msscript_hunt_end %d",id)

	return 1
}

// how many of msscript's hunters of the side were killed since this was asked last (the count starts again at 0)
public H9Guards_HuntKilled(id,side)
{
	if(id < 1 || id > MAX_PLAYERS || (side != ARP_H9_TEAM_MSR && side != ARP_H9_TEAM_INSURRECTION))
		return 0

	new n = g_HuntKilled[id][side - 1]
	g_HuntKilled[id][side - 1] = 0

	return n
}

// how many of msscript's hunters of the side (1 the Republic, 2 the Insurrection) are still after him: none left is a beaten wave
public H9Guards_HuntLeft(id,side)
	return id >= 1 && id <= MAX_PLAYERS && (side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION) ? g_HuntLeft[id][side - 1] : 0
