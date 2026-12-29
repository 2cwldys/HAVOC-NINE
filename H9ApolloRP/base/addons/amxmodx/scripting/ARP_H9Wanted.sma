#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <sqlx>
#include <ApolloRP>
#include <tsfun>
#include <ApolloRP_Chat>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Cover>
#include <ApolloRP_H9Cloak>
#include <ApolloRP_H9Ctx>
#include <ApolloRP_H9Siege>
#include <ApolloRP_H9Wanted>
#include <ApolloRP_H9MiningMaps>

// ARP_Zones
native ARP_GetUserZone(id,zone[],len)

// H9: ARP_H9Wanted -- the bounties the factions set on a player, and the law of the Middle Sea Republic's patrols.
//
// BOUNTIES (arp_h9_wanted 1, while team play runs). Who hurts or kills the bots and the players of a faction has a bounty with it: the Middle Sea Republic, the Insurrection and
// each player-made faction keep their own (ARP_H9_SideOf); the Proletarians are no faction and keep none. So has who cuffs, ties or gags them, takes things from them in a
// search, or robs a shop or picks a lock in a town they hold (H9Wanted_Crime), or kills a Proletarian bot or a citizen of msscript's there (civil_kill, CmdCivilianKilled), or kills one of its salesmen there (arp_h9_salesmen: five stars at once), or forces a door there with an Electronic Lockpick (ARP_H9Lockpick: four stars at once, H9Wanted_StarsCrime). It sinks with the time he plays. From arp_h9_wanted_attack on the bots of
// that faction attack him on sight (RCBot reads arp_h9_wanted_for: rcbot-patch CHANGE 20), and its members see it when they look at him (H9Wanted_Seen, which ARP_Core's plaque asks).
// A disguise hides him from both. It is gone when
//   he pays it to a member of the faction, player or bot, with /paybounty or the entry of the context menu on him;
//   somebody of that faction kills him;
//   he is let out of cuffs or jail that a faction which has a bounty on him put him in: he has served his time, and every bounty on him is gone.
// While he is cuffed or in jail no bot attacks him (arp_h9_wanted_spare), and whoever is of the faction that holds him or has a bounty on him cannot hurt him.
// They are kept with the character, in the table arp_h9_wanted.
// Between a player-made faction and a side it is at war with (ARP_H9_Relation, docs\ARP_FACTIONS.txt) nothing of this is a crime and no bounty goes up. The sides of friends cannot hurt
// each other, with arp_h9_wanted 0 too (friends_of).
//
// THE LAW. tsrp_roambots has the patrols stop people, and asks here (H9Law_*, callfunc) who may be stopped, what he carries that he may not, and for the fine. Weapons: the Permitted
// License covers the permitted ones, the Restricted License these and the restricted ones, no license the prohibited ones. Which a weapon is, the gun shops of the map's npcs.ini say
// (addgun "item price class": 0 permitted, 1 restricted), and for a weapon no shop has, its item's description. Contraband: what the map's black market dealers sell and nobody else
// does, and every item whose name has a piece of arp_h9_law_contraband in it, a weapon too, whatever licence he has. The shops and dealers of the maps in arp_h9_law_maps count on every map. The fine is arp_h9_law_fine for each, from the wallet, then from the bank, which may go below zero.
// The crystals and Spice of ARP_H9Mining (docs\ARP_MINING.txt) say themselves whether they are contraband (H9Mine_Contraband) and what each unit of them is fined (H9Mine_Fine): that fine
// for each unit found, the whole stack counted, in place of arp_h9_law_fine.
// Tools: a weapon whose item's name has a piece of arp_h9_law_tools in it (the Mining Laser, the Flashlight) is no weapon to the law: no licence is needed for it, a search never fines or takes it,
// and a patrol never stops anybody for holding it (gun_covered). Listed in arp_h9_law_contraband too, it is contraband.
//
// MINING MAPS (arp_h9_mining_ffa 1; configs\arp\mining_maps.ini, include\ApolloRP_H9MiningMaps.inc; docs\ARP_WANTED.txt). There anyone may fight anyone: no bounty for hurting or
// killing a player or a bot of another side or a Proletarian, nor a citizen, a salesman or a soldier of msscript's; friends' sides and a prisoner in custody can be hurt. Within one side
// (the Republic, the Insurrection, one faction of players) the bounty with the own side stays, with arp_h9_mining_ffa_teamkill 1 (stock). Crimes other than hurting and killing, the law's
// searches and fines stay as they are. Who comes to such a map is told once.
//
// SELF-DEFENCE (arp_h9_selfdefence 1). Whoever kills a Proletarian that struck him first, or a roaming one that went for him because he shoved it (tsrp_roambots' tsrp_roambots_fights), has
// killed no innocent: no reputation lost, no unlawful kill (innocent_kill), no stars (civil_kill). The first blow decides, a shove is none; hitting somebody until he hits back is no defence.
//
// ACCIDENTS (arp_h9_accident 1). A stray blow of a player's at a bot that is not his enemy and does not fight him does nothing: no harm, no fight, no bounty, and he is told. Whoever hits
// the same one again within W_ACC_AGAIN seconds means it: that blow counts, and all after it. What lands within W_ACC_BURST seconds of the first is the same accident (a shotgun's pellets).
// More than arp_h9_accident_most damage at once, an explosion and a thrown thing are no accident. msscript's citizens, guards and traders have the same rule (msscript's accident.cpp, which
// says arp_h9_accident_told <player> <npc>).
//
// PROLETARIANS ON ADVENTURE MAPS (arp_h9_adventure_prole_kills 1). An adventure map has no towns, so no innocent dies there by the town's rule; with this a Proletarian player whom no
// side wants, killed there by a member of the Republic or the Insurrection, is an innocent for ARP_H9Ranks (H9Rank_Kill, innocent 2), on a mining map too.
// With arp_h9_adventure_prole_stars 1 the Republic is the law of an adventure map, a mining map too, as a town's holder is in a town: who kills a Proletarian bot, or a
// Proletarian player whom nobody wants (arp_h9_wanted_civil_people), and is not of the Republic, has arp_h9_wanted_civil with the Republic, a faction at war with it too.

#define W_ACC_BURST 0.4             // ACCIDENTS: seconds in which what lands is still the first blow
#define W_ACC_AGAIN 60.0            // a second blow within so many seconds is meant
#define W_ACC_KEEP 30.0             // and so is every one until so many seconds after the last
#define W_SIDES      8           // the factions that can have a bounty on one player at a time; a ninth takes the place of the smallest
#define W_TASK       5471
#define W_SETTLE     5.0         // after a join, before ARP_JailMod is asked about him: his class is loading
#define W_SINK_EVERY 10          // seconds between two steps of the sinking
#define W_REACH      200
#define W_KINDS      5           // H9_CRIME_*
#define W_CRIMES     16          // the last crimes remembered for each player
#define W_CRIME_AGAIN 60.0       // seconds before the same crime against the same victim counts again
#define W_ROWS       4           // the factions H9Wanted_List names
#define W_TEXT       160         // "side:bounty side:bounty": a character's bounties as they are saved, then "k<killer>:<day>" for each g_Paid
#define W_PAID       5           // the last players who were paid for killing one player

#define LAW_ITEMS    2048
#define LAW_BLOCK    100
#define LAW_GUNS     64
#define LAW_CASE     29          // TS's briefcase: the map's, nobody's weapon
#define LAW_LINE     130         // characters of one line that names what was found

#define CLASS_PERMITTED  1
#define CLASS_RESTRICTED 2
#define CLASS_PROHIBITED 3

new p_On,p_Hit,p_Kill,p_Max,p_Sink,p_Attack,p_Pay,p_Payee,p_Own
new p_Crime,p_Civil,p_CivilPeople,p_TownLaw,p_Reward,p_Again
new p_For,p_Spare
new p_Fine,p_Take,p_Dealers,p_Contraband,p_Maps
new p_LawStars                    // arp_h9_law_contraband_stars: the stars a search that finds contraband puts on him
new p_LawSeize                    // arp_h9_law_player_seize: a player cop's search fines and takes as a patrol's does
new p_LawTools                    // arp_h9_law_tools: the weapons that are tools, which the law never fines, takes or stops anybody for
new g_LawStarAt[MAX_PLAYERS + 1]  // when such a search last did (get_systime): once a minute at most
new p_Payoff,p_PayoffPct                          // the Black Market pays off every bounty (payoff_cost)

new g_Side[MAX_PLAYERS + 1][W_SIDES]
new g_Bounty[MAX_PLAYERS + 1][W_SIDES]
new g_Paid[MAX_PLAYERS + 1][W_PAID],g_PaidDay[MAX_PLAYERS + 1][W_PAID]   // who was paid for killing him (killer_of) and the day, the newest first; 0: none
new Float:g_HitAt[MAX_PLAYERS + 1]
new Float:g_BumpAt[MAX_PLAYERS + 1][MAX_PLAYERS + 1]    // [a][b]: when a first struck the bot b by accident (ACCIDENTS), 0.0 never
new Float:g_MeantTo[MAX_PLAYERS + 1][MAX_PLAYERS + 1]   // [a][b]: until then a's blows at b are meant
new bool:g_First[MAX_PLAYERS + 1][MAX_PLAYERS + 1]   // [a][b]: a struck b before b struck him, since both last came to life
new g_CrimeKey[MAX_PLAYERS + 1][W_CRIMES],Float:g_CrimeAt[MAX_PLAYERS + 1][W_CRIMES]
new Float:g_ToldAt[MAX_PLAYERS + 1]
new Float:g_Joined[MAX_PLAYERS + 1]
new bool:g_Held[MAX_PLAYERS + 1]                // cuffed or in jail at the last look
new g_HeldBy[MAX_PLAYERS + 1]                   // the faction that cuffed or jailed him, 0 for none
new bool:g_HeldLaw[MAX_PLAYERS + 1]             // that faction was the law of the town they stood in
new bool:g_Looked[MAX_PLAYERS + 1]              // the first look since he joined has been taken
new Float:g_Health
new g_SinkIn = W_SINK_EVERY
new g_ForNow[512],g_SpareNow[512]
new p_Defence                      // arp_h9_selfdefence
new p_Accident,p_AccMost           // arp_h9_accident, arp_h9_accident_most
new p_AdvProle                     // arp_h9_adventure_prole_kills
new p_AdvStars                     // arp_h9_adventure_prole_stars
new bool:g_FfaTold[MAX_PLAYERS + 1] // told this map that it is a mining map, free for all
#define W_FFA_TASK   5500          // + id: the word that this map is free for all

new g_CharKey[MAX_PLAYERS + 1][36]
new g_Seq[MAX_PLAYERS + 1]
new bool:g_Loaded[MAX_PLAYERS + 1]
new g_Saved[MAX_PLAYERS + 1][W_TEXT]
new bool:g_TableMade

new g_ItemClass[LAW_ITEMS]                      // CLASS_*, as the gun shops of the map say; 0 for none
new bool:g_ItemDealer[LAW_ITEMS]                // a black market dealer of the map sells it
new bool:g_ItemShop[LAW_ITEMS]                  // and so does somebody else
new g_Permitted,g_Restricted
new bool:g_LawRead

public plugin_natives()
	set_native_filter("wanted_filter")

// what other plugins have to be there for; asked only while they run
public wanted_filter(const name[],index,trap)
{
	#pragma unused index,trap

	return equal(name,"ARP_H9CtxAdd") || equal(name,"ARP_GetUserZone") || equal(name,"ARP_H9_Town",11) || equal(name,"ARP_H9_Siege",12) ? PLUGIN_HANDLED : PLUGIN_CONTINUE
}

public plugin_init()
{
	ARP_RegisterPlugin("H9 Wanted","1.0","H9","The factions' bounties on players, and the law of the patrols")

	p_On = register_cvar("arp_h9_wanted","0")
	p_Hit = register_cvar("arp_h9_wanted_hit","25")
	p_Kill = register_cvar("arp_h9_wanted_kill","500")
	p_Crime = register_cvar("arp_h9_wanted_crime","100")
	p_Civil = register_cvar("arp_h9_wanted_civil","0")
	// 1: arp_h9_wanted_civil also for killing a Proletarian player who was wanted by nobody; 0: Proletarian bots alone (stock)
	p_CivilPeople = register_cvar("arp_h9_wanted_civil_people","0")
	p_Max = register_cvar("arp_h9_wanted_max","10000")
	p_Sink = register_cvar("arp_h9_wanted_sink","100")
	p_Attack = register_cvar("arp_h9_wanted_attack","1000")
	p_Pay = register_cvar("arp_h9_wanted_pay","100")
	// a Black Market dealer pays off every bounty on a player at once for their sum and this many percent more; 0 for none
	p_Payoff = register_cvar("arp_h9_wanted_payoff","0")
	p_PayoffPct = register_cvar("arp_h9_wanted_payoff_pct","20")
	p_Payee = register_cvar("arp_h9_wanted_payee","1")
	p_Own = register_cvar("arp_h9_wanted_own","1")
	p_TownLaw = register_cvar("arp_h9_town_law","0")
	p_Reward = register_cvar("arp_h9_wanted_reward","0")
	p_Again = register_cvar("arp_h9_wanted_again","7")
	p_Fine = register_cvar("arp_h9_law_fine","500")
	p_Take = register_cvar("arp_h9_law_take","0")

	// the hunters, which tsrp_roambots runs
	register_cvar("arp_h9_hunters","0")
	register_cvar("arp_h9_hunters_all","6")
	register_cvar("arp_h9_hunters_near","800")
	register_cvar("arp_h9_hunters_far","2000")
	register_cvar("arp_h9_hunters_wait","60")
	register_cvar("arp_h9_hunters_again","300")
	// who hunts: 1 the faction's bots (tsrp_roambots), 2 msscript's soldiers (ARP_H9Guards), 3 both, a wave split by arp_h9_hunters_ms_share percent to msscript
	register_cvar("arp_h9_hunters_kind","1")
	register_cvar("arp_h9_hunters_ms_share","50")

	// .follow, which tsrp_roambots hears
	register_cvar("arp_h9_follow","0")
	p_Dealers = register_cvar("arp_h9_law_dealers","Black Market")
	p_Contraband = register_cvar("arp_h9_law_contraband","Smuggler;M61 Grenade;Combat Shielding (Blue);Combat Shielding (Violet)")
	// tools, not weapons: a weapon whose item's name has one of these pieces in it (";" between) is covered without a licence, so a search, a patrol's seizure and
	// a patrol that sees it in hand leave it alone (gun_covered). arp_h9_law_contraband still wins: a tool listed there is contraband
	p_LawTools = register_cvar("arp_h9_law_tools","Mining Laser;Flashlight")
	// stars of a bounty with the town's holder for contraband a search finds: a patrol's or an NPC's (H9Law_Search, H9Law_Seize) and one by a member
	// of the side that holds the town where he stands (ARP's Player_Search); once a minute at most for one player. 0: a search only fines and takes
	p_LawStars = register_cvar("arp_h9_law_contraband_stars","0")
	// 1: a search by a member of the side that holds the town where he stands, in peace, fines and takes what a patrol's search would (the weapons no
	// licence of his covers and the contraband, with arp_h9_law_take), as it opens; the search window shows what is left. 0: the searcher takes by hand
	p_LawSeize = register_cvar("arp_h9_law_player_seize","0")
	p_Maps = register_cvar("arp_h9_law_maps","")
	// mining maps free for all (include\ApolloRP_H9MiningMaps.inc reads them, for ARP_H9Ranks too). 1: a map of configs\arp\mining_maps.ini is free for all; 0: the law holds there
	register_cvar("arp_h9_mining_ffa","0")
	// 1: a blow or a kill within one side keeps its rules on a mining map (the bounty with the own side, the question of arp_h9_forgive); 0: free too
	register_cvar("arp_h9_mining_ffa_teamkill","1")
	// the sides whose members still pay for an innocent on a mining map (ARP_H9Ranks: reputation, a strike, a demotion): msr, ins, f (a faction of players), space between
	register_cvar("arp_h9_mining_ffa_ranks","msr")
	// 1: a Proletarian player whom no side wants, killed on an adventure map by a member of the Republic or the Insurrection, is an innocent (ARP_H9Ranks)
	// 1: a Proletarian who struck first, or fought for a shove, is no innocent to whom he struck
	p_Defence = register_cvar("arp_h9_selfdefence","1")
	// 1: the first light blow at a bot or an NPC that is no enemy does nothing, a second one counts; the damage from which on the first counts too
	p_Accident = register_cvar("arp_h9_accident","1")
	p_AccMost = register_cvar("arp_h9_accident_most","60")
	register_srvcmd("arp_h9_accident_told","CmdAccidentTold",-1,"<player> <npc entity> - msscript's word that a stray blow of his at one of its people did nothing (arp_h9_accident)")
	p_AdvProle = register_cvar("arp_h9_adventure_prole_kills","0")
	// 1: on an adventure map (a mining map too) the Republic is the law for the Proletarians: who kills one and is not of the Republic has arp_h9_wanted_civil with it
	p_AdvStars = register_cvar("arp_h9_adventure_prole_stars","0")

	// set here, read by RCBot; they outlive a map
	p_For = register_cvar("arp_h9_wanted_for","",FCVAR_SPONLY)
	p_Spare = register_cvar("arp_h9_wanted_spare","",FCVAR_SPONLY)
	set_pcvar_string(p_For,"")
	set_pcvar_string(p_Spare,"")

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	ARP_RegisterEvent("Player_Cuffed","EventCuffed")
	ARP_RegisterEvent("Player_Jail","EventJail")
	ARP_RegisterEvent("Player_Search","EventSearch")

	ARP_RegisterChat("/wanted","SayWanted","- says which factions have a bounty on you")
	ARP_RegisterChat("/paybounty","SayPay","- pays the bounty that the faction of the person you are looking at has on you")

	ARP_AddCommand("arp_wanted","(ADMIN) <player> [faction number] [bounty] - shows a player's bounties, or sets one (1 the Republic, 2 the Insurrection, 100 and the number of a player-made one)")
	register_concmd("arp_wanted","CmdWanted",_,"<player> [faction number] [bounty] - shows a player's bounties, or sets one")
	register_srvcmd("arp_h9_salesman_killed","CmdSalesmanKilled",-1,"<npc entity> <killer> - msscript's word that a salesman of Apollo RP was killed (arp_h9_salesmen)")
	register_srvcmd("arp_h9_civilian_killed","CmdCivilianKilled",-1,"<x> <y> <z> <killer> - msscript's word that a citizen on foot was killed (arp_h9_civilians)")

	RegisterHam(Ham_TakeDamage,"player","HurtBefore")
	RegisterHam(Ham_TakeDamage,"player","HurtAfter",1)
	register_event("DeathMsg","EventDeath","a")
	RegisterHam(Ham_Spawn,"player","SpawnAfter",1)

	set_task(1.0,"wanted_tick",W_TASK,_,_,"b")
}

public plugin_end()
{
	set_pcvar_string(p_For,"")
	set_pcvar_string(p_Spare,"")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(W_TASK)
	pause("d")
}

public client_putinserver(id)
{
	wanted_forget(id)
	g_FfaTold[id] = false
	g_Joined[id] = get_gametime()
}

public client_disconnected(id)
{
	wanted_save(id)
	wanted_forget(id)
}

wanted_forget(id)
{
	wanted_clear(id)
	arrayset(g_Paid[id],0,W_PAID)
	g_CharKey[id][0] = 0
	g_Seq[id]++
	g_Loaded[id] = false
	g_Saved[id][0] = 0
	g_HitAt[id] = 0.0
	for(new i;i < W_CRIMES;i++)
	{
		g_CrimeKey[id][i] = 0
		g_CrimeAt[id][i] = -W_CRIME_AGAIN
	}
	g_ToldAt[id] = 0.0
	g_Held[id] = false
	g_HeldBy[id] = 0
	g_HeldLaw[id] = false
	g_Looked[id] = false
}

wanted_clear(id)
	for(new i;i < W_SIDES;i++)
	{
		g_Side[id][i] = 0
		g_Bounty[id][i] = 0
	}

// a plugin that is in the list and runs. A call into one that did not load would end the caller's function
bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

bool:person(id)
	return id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) && !is_user_bot(id)

// ------------------------------------------------------------------------------------------------------------------------------------------------------ the bounties

// a faction that keeps bounties: everyone's but the Proletarians'
bool:side_keeps(side)
	return side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION || side > ARP_H9_SIDE_BASE

// whether a bounty of this height has the bots of the faction attack him on sight; a player-made faction has no bots
bool:on_sight(side,amount)
{
	new attack = get_pcvar_num(p_Attack)

	return attack > 0 && amount >= attack && (side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION)
}

side_title(side,out[],len)
{
	out[0] = 0
	if(side > ARP_H9_SIDE_BASE)
		ARP_H9_FactionTitle(side - ARP_H9_SIDE_BASE,out,len)
	else
		ARP_H9_TeamName(side,out,len)

	if(!out[0])
		copy(out,len,"a faction")
}

bounty_of(id,side)
{
	if(side)
		for(new i;i < W_SIDES;i++)
			if(g_Side[id][i] == side)
				return g_Bounty[id][i]

	return 0
}

bounty_set(id,side,amount)
{
	new at = -1,least = 0
	for(new i;i < W_SIDES;i++)
	{
		if(g_Side[id][i] == side)
		{
			at = i
			break
		}
		if(!g_Side[id][i] && at < 0)
			at = i
		if(g_Bounty[id][i] < g_Bounty[id][least])
			least = i
	}

	if(at < 0)
		at = least

	g_Side[id][at] = amount > 0 ? side : 0
	g_Bounty[id][at] = max(amount,0)
}

// whether a player and a side are at war, one of them a faction that players made. Between the Republic and the Insurrection bounties go up as between any two
bool:war_with(id,side)
{
	new own = ARP_H9_SideOf(id)

	return (own > ARP_H9_SIDE_BASE || side > ARP_H9_SIDE_BASE) && ARP_H9_Relation(own,side) == H9_REL_WAR
}

// whether two players cannot hurt each other because their sides are friends
bool:friends_of(id,by)
	return ARP_H9_Allied(ARP_H9_SideOf(id),ARP_H9_SideOf(by)) != 0

// the bounty of a faction on a player goes up; he is told when it becomes one, and when its bots attack him from now on. At war nothing between the two is a crime, but for what he does
// to others (war)
bounty_add(id,side,amount,bool:war = false,bool:own = false)
{
	if(amount < 1 || !side_keeps(side) || !person(id) || (!own && !get_pcvar_num(p_Own) && ARP_H9_SideOf(id) == side))
		return
	if(!war && war_with(id,side))
		return

	new was = bounty_of(id,side),now = min(was + amount,max(get_pcvar_num(p_Max),1))
	if(now <= was)
		return

	bounty_set(id,side,now)

	new title[40]
	if(!on_sight(side,was) && on_sight(side,now))
	{
		side_title(side,title,39)
		ARP_ClientPrint(id,"%s wants you: the bounty is $%d, and its patrols attack you on sight. Pay it to one of its members (/paybounty).",title,now)
		wanted_publish()
	}
	else if(!was)
	{
		side_title(side,title,39)
		ARP_ClientPrint(id,"%s has put a bounty of $%d on you. /wanted shows it.",title,now)
	}
}

// Whether somebody is in lawful custody: held by the Republic, who keeps the jails, by the law of a town, or by a faction that has a bounty on him. Who was cuffed by anybody else is a victim
bool:custody(id)
	return id >= 1 && id <= MAX_PLAYERS && g_Held[id] && (g_HeldBy[id] == ARP_H9_TEAM_MSR || g_HeldLaw[id] || bounty_of(id,g_HeldBy[id]))

// A crime other than hurting and killing (callfunc; include\ApolloRP_H9Wanted.inc has the kinds and the calls): id did it to victim, or with victim 0 to the faction side. 1 when
// the faction put arp_h9_wanted_crime on him for it. It counts once a minute for each kind and victim. It is none when the Republic's police or the law of the town cuff or search somebody, when the
// victim is in custody, and when the faction of id has a bounty on the victim.
public H9Wanted_Crime(id,victim,side,kind)
{
	if(!get_pcvar_num(p_On) || !person(id) || kind < 1 || kind > W_KINDS || victim == id || victim < 0 || victim > MAX_PLAYERS || (victim && !is_user_connected(victim)))
		return 0

	new own = ARP_H9_SideOf(id)
	if(victim)
	{
		side = ARP_H9_SideOf(victim)
		if(custody(victim) || (side_keeps(own) && bounty_of(victim,own)))
			return 0
		if((kind == H9_CRIME_CUFF || kind == H9_CRIME_TAKE) && ((own == ARP_H9_TEAM_MSR && ARP_IsCop(id)) || H9Law_Town(id,H9_LAW_IS,0)))
			return 0
	}

	new was = bounty_of(id,side),Float:now = get_gametime(),key = (victim ? get_user_userid(victim) : -side) * (W_KINDS + 1) + (victim ? kind : -kind),oldest
	for(new i;i < W_CRIMES;i++)
	{
		if(g_CrimeKey[id][i] == key && now - g_CrimeAt[id][i] < W_CRIME_AGAIN)
			return 0
		if(g_CrimeAt[id][i] < g_CrimeAt[id][oldest])
			oldest = i
	}

	bounty_add(id,side,get_pcvar_num(p_Crime))
	if(bounty_of(id,side) <= was)
		return 0

	g_CrimeKey[id][oldest] = key
	g_CrimeAt[id][oldest] = now

	return 1
}

// the key of the town a player stands in, as the zones of the map are named
bool:town_at(id,town[],len)
{
	if(!runs("ARP_Siege.amxx") || !runs("ARP_Zones.amxx"))
		return false

	new zone[64],name[64]
	ARP_GetUserZone(id,zone,63)
	if(!zone[0])
		return false

	for(new i;i < ARP_H9_TownCount();i++)
	{
		ARP_H9_TownKey(i,town,len)
		ARP_H9_TownName(town,name,63)
		if(equali(zone,name))
			return true
	}

	return false
}

// The law of the town a player stands in (callfunc; include\ApolloRP_H9Wanted.inc, H9_LAW_*)
public H9Law_Town(id,what,unused)
{
	#pragma unused unused

	new town[16]
	if(!get_pcvar_num(p_TownLaw) || id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || !get_cvar_num("arp_teamplay_on") || !town_at(id,town,15))
		return 0

	new side = ARP_H9_TownHolder(town)
	if(!side_keeps(side))
		return 0
	if(what == H9_LAW_SIDE)
		return side
	if(what == H9_LAW_IS)
		return ARP_H9_SideOf(id) == side

	new num,last = min(get_maxplayers(),MAX_PLAYERS)
	for(new i = 1;i <= last;i++)
		if(i != id && is_user_connected(i) && ARP_H9_SideOf(i) == side)
			num++

	return num
}

// id wants to rob somebody where he stands and the place asks for this many police (callfunc, ARP_RobMod): 1 when enough of the faction that holds the town are in the game, 0 when not
// or when the town is his own faction's, and he has been told, -1 when no faction is the law here
public H9Law_Rob(id,need,unused)
{
	#pragma unused unused

	new side = H9Law_Town(id,H9_LAW_SIDE,0)
	if(!side)
		return -1

	new title[40]
	side_title(side,title,39)
	if(ARP_H9_SideOf(id) == side)
	{
		ARP_ClientPrint(id,"%s holds this town: you cannot rob your own shops and banks.",title)
		return 0
	}
	if(H9Law_Town(id,H9_LAW_COUNT,0) >= need)
		return 1

	ARP_ClientPrint(id,"%s holds this town, and not enough of its members are in the server to rob this place (%d needed).",title,need)

	return 0
}

// The same against the faction that holds a town: of the property this door belongs to, when it is locked and he has no key to it; with door 0 of the town he stands in
public H9Wanted_TownCrime(id,door,kind)
{
	if(!person(id) || !runs("ARP_Siege.amxx"))
		return 0

	new town[16]
	if(door)
	{
		new property = pev_valid(door) ? property_of(door) : 0
		if(property < 1 || !ARP_PropertyGetLocked(property) || ARP_H9_PropertyKey(property,id) || !ARP_H9_TownOfProperty(property,town,15))
			return 0
	}
	else if(!town_at(id,town,15))
		return 0

	return H9Wanted_Crime(id,0,ARP_H9_TownHolder(town),kind)
}

property_of(door)
{
	new name[33]
	pev(door,pev_targetname,name,32)

	return ARP_PropertyMatch(name,door)
}

// A crime that wants him with this many stars at least (callfunc; include\ApolloRP_H9Wanted.inc, h9_crime_stars): the faction that holds the town he stands in (the zone box of the
// point, ARP_SiegeDoors, else the zone he is in) raises its bounty on him to what those stars take (h9_stars) when he has less with it. The side when it did; 0 when it did not: with
// arp_h9_wanted 0, outside every town, in a town the Proletarians hold, at war with the holder, his own side with arp_h9_wanted_own 0, or when he has as many stars already
public H9Wanted_StarsCrime(id,stars,unused)
{
	#pragma unused unused

	if(!get_pcvar_num(p_On) || !person(id) || stars < 1 || !runs("ARP_Siege.amxx"))
		return 0

	new town[16],Float:at[3]
	pev(id,pev_origin,at)
	if(!civil_town(at,town,15) && !town_at(id,town,15))
		return 0

	new side = ARP_H9_TownHolder(town),attack = get_pcvar_num(p_Attack)
	if(!side_keeps(side))
		return 0
	if(attack < 1)
		attack = 1000

	new want = stars_bounty(stars,attack)
	new was = bounty_of(id,side)
	if(was >= want)
		return 0

	bounty_add(id,side,want - was)
	if(bounty_of(id,side) <= was)
		return 0

	new title[40],place[64],now = bounty_of(id,side),n = h9_stars(now,attack)
	side_title(side,title,39)
	ARP_H9_TownName(town,place,63)
	ARP_ClientPrint(id,"%s holds %s, and wants you now: %d star%s, a bounty of $%d.",title,place[0] ? place : town,n,n == 1 ? "" : "s",now)
	wanted_publish()

	return side
}

// the bounty that so many stars take (h9_stars), attack being arp_h9_wanted_attack (1000 when below 1)
stars_bounty(stars,attack)
	return stars >= 5 ? attack * 5 : stars == 4 ? attack : stars == 3 ? max(attack / 2,1) : stars == 2 ? max(attack / 4,1) : 1

// ARP_H9Ranks (callfunc): a member of a side killed one of his own side and was not forgiven (arp_h9_forgive). That side raises its bounty on him to what so many stars take, as
// H9Wanted_StarsCrime does but wherever he is, and even with arp_h9_wanted_own 0. The stars he has with it after; 0 when nothing changed (arp_h9_wanted 0, a bot, the Proletarians, who keep
// no bounties, or as many stars already)
public H9Wanted_SideStars(id,side,stars)
{
	if(!get_pcvar_num(p_On) || !person(id) || stars < 1 || !side_keeps(side))
		return 0

	new attack = get_pcvar_num(p_Attack)
	if(attack < 1)
		attack = 1000

	new was = bounty_of(id,side),want = stars_bounty(stars,attack)
	if(was >= want)
		return 0

	bounty_add(id,side,want - was,true,true)
	if(bounty_of(id,side) <= was)
		return 0

	wanted_publish()

	return h9_stars(bounty_of(id,side),attack)
}

// the player behind a blow: the one who struck it, or whose the thing is
striker(by)
{
	if(by < 1)
		return 0
	if(by > MaxClients && pev_valid(by))
		by = pev(by,pev_owner)

	return by >= 1 && by <= MAX_PLAYERS && is_user_connected(by) ? by : 0
}

public HurtBefore(id,inflictor,by,Float:damage,bits)
{
	pev(id,pev_health,g_Health)

	new friend = striker(by)
	if(friend && friend != id && friends_of(id,friend) && !h9_mining_free(ARP_H9_SideOf(friend),ARP_H9_SideOf(id)))
	{
		if(!is_user_bot(friend) && get_gametime() - g_ToldAt[friend] > 3.0)
		{
			g_ToldAt[friend] = get_gametime()
			ARP_ClientPrint(friend,"Your factions are friends: you cannot harm each other.")
		}

		return HAM_SUPERCEDE
	}

	if(friend && accident(id,friend,inflictor,damage,bits))
		return HAM_SUPERCEDE

	if(!get_pcvar_num(p_On) || !g_Held[id])
		return HAM_IGNORED

	by = striker(by)
	if(!by || by == id)
		return HAM_IGNORED

	// cuffed or in jail: who has him, or wants him, does not touch him. On a mining map free for all anyone does
	new side = ARP_H9_SideOf(by)
	if(!side_keeps(side) || (side != g_HeldBy[id] && !bounty_of(id,side)) || h9_mining_free(side,ARP_H9_SideOf(id)))
		return HAM_IGNORED

	if(!is_user_bot(by) && get_gametime() - g_ToldAt[by] > 3.0)
	{
		g_ToldAt[by] = get_gametime()
		ARP_ClientPrint(by,"He is in custody: he serves his time, and your faction does not touch him.")
	}

	return HAM_SUPERCEDE
}

public HurtAfter(id,inflictor,by,Float:damage,bits)
{
	if(!get_pcvar_num(p_On))
		return

	new Float:now
	pev(id,pev_health,now)
	by = striker(by)
	if(now < g_Health)
	{
		first_blow(by,id)
		guards_hurt(id,by)
		blow(id,by)
	}
}

// ARP_H9Guards: with faction AI whoever hurt a member of a side is its foe a while (the faction's soldiers help him)
guards_hurt(id,by)
{
	if(!by || by == id || by > MAX_PLAYERS || !runs("ARP_H9Guards.amxx") || callfunc_begin("H9Guards_MemberHurt","ARP_H9Guards.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(by)
	callfunc_end()
}

// ARP_H9Shielding: a player's combat shielding took a blow of another's, which cost him no health or less
public ARP_H9_ShieldTook(id,by)
	if(get_pcvar_num(p_On))
	{
		by = striker(by)
		first_blow(by,id)
		blow(id,by)
	}

// by struck id: the first of the two to do so in this life of both is kept (SELF-DEFENCE)
first_blow(by,id)
	if(by && by != id && by <= MAX_PLAYERS && id <= MAX_PLAYERS && !g_First[id][by])
		g_First[by][id] = true

// a new life: nobody has struck him yet, and he nobody
public SpawnAfter(id)
	if(id >= 1 && id <= MAX_PLAYERS && is_user_alive(id))
		for(new i = 1;i <= MAX_PLAYERS;i++)
		{
			g_First[id][i] = false
			g_First[i][id] = false
			g_BumpAt[id][i] = g_BumpAt[i][id] = 0.0
			g_MeantTo[id][i] = g_MeantTo[i][id] = 0.0
		}

// ACCIDENTS: whether this blow of by's at the bot id was none he meant, and does nothing
bool:accident(id,by,inflictor,Float:damage,bits)
{
	if(!get_pcvar_num(p_Accident) || id == by || !is_user_bot(id) || is_user_bot(by) || (bits & DMG_BLAST) || (inflictor > MaxClients && inflictor != by)
		|| damage > get_pcvar_float(p_AccMost) || !is_user_alive(id))
		return false

	new Float:now = get_gametime()
	if(now < g_MeantTo[by][id])
	{
		g_MeantTo[by][id] = now + W_ACC_KEEP
		return false
	}
	// it struck him first, or fights him, or they are enemies: he only fights
	if(g_First[id][by] || roambot_asks("tsrp_roambots_onhim",id,by) || h9_mining_free(ARP_H9_SideOf(by),ARP_H9_SideOf(id)) || foes(by,id))
		return false

	new Float:since = now - g_BumpAt[by][id]
	if(g_BumpAt[by][id] > 0.0 && since < W_ACC_BURST)
		return true
	if(g_BumpAt[by][id] > 0.0 && since < W_ACC_AGAIN)
	{
		g_MeantTo[by][id] = now + W_ACC_KEEP
		return false
	}

	new name[33]
	g_BumpAt[by][id] = now
	get_user_name(id,name,32)
	accident_told(by,name)
	return true
}

accident_told(by,const name[])
	client_print(by,print_chat,"[ARP] You hit %s by accident: it does not count. Hit again and it does.",name)

public CmdAccidentTold()
{
	new arg[12],name[33]
	read_argv(1,arg,11)
	new by = str_to_num(arg)
	read_argv(2,arg,11)
	new npc = str_to_num(arg)
	if(by < 1 || by > MaxClients || !is_user_connected(by) || npc <= MaxClients || !pev_valid(npc))
		return PLUGIN_HANDLED
	pev(npc,pev_noise2,name,32)
	accident_told(by,name[0] ? name : "somebody")

	return PLUGIN_HANDLED
}

// a yes or no of the roaming bots' plugin on a bot and a player; no without it
bool:roambot_asks(const func[],bot,player)
{
	if(!runs("tsrp_roambots.amxx") || callfunc_begin(func,"tsrp_roambots.amxx") != 1)
		return false
	callfunc_push_int(bot)
	callfunc_push_int(player)

	return callfunc_end() > 0
}

// enemies by the marks' rule (ARP_FactionMarks), as the radar has it
bool:foes(one,two)
{
	new a = ARP_H9_SideOf(one),b = ARP_H9_SideOf(two)
	if(!runs("ARP_FactionMarks.amxx") || callfunc_begin("H9Marks_Hostile","ARP_FactionMarks.amxx") != 1)
		return (a == ARP_H9_TEAM_MSR && b == ARP_H9_TEAM_INSURRECTION) || (a == ARP_H9_TEAM_INSURRECTION && b == ARP_H9_TEAM_MSR)
	callfunc_push_int(one)
	callfunc_push_int(two)
	callfunc_push_int(a)
	callfunc_push_int(b)

	return callfunc_end() > 0
}

// whether by, who kills id, only defended himself: id struck first, or is a roaming bot that went for him because he shoved it
bool:defended(by,id)
{
	if(!get_pcvar_num(p_Defence))
		return false
	if(g_First[id][by])
		return true
	return is_user_bot(id) && roambot_asks("tsrp_roambots_fights",id,by)
}

// a player was struck by another: at most one a second counts. Nobody is blamed for striking one whom his own faction wants, as nobody is for killing him (EventDeath)
blow(id,by)
{
	if(!by || by == id || !person(by) || (g_HitAt[by] > 0.0 && get_gametime() - g_HitAt[by] < 1.0))
		return
	if(person(id) && bounty_of(id,ARP_H9_SideOf(id)) > 0)
		return
	// a mining map free for all: nobody minds it, but within one side
	if(h9_mining_free(ARP_H9_SideOf(by),ARP_H9_SideOf(id)))
		return

	g_HitAt[by] = get_gametime()
	bounty_add(by,ARP_H9_SideOf(id),get_pcvar_num(p_Hit))
}

// a number for a player's game, the same with every character of his and on every server; never 0
killer_of(id)
{
	new authid[36],hash = 5381
	get_user_authid(id,authid,35)
	for(new i;authid[i];i++)
		hash = hash * 33 + authid[i]

	return max(hash & 0xFFFFFFF,1)
}

// whether he was paid for killing id within arp_h9_wanted_again days
bool:paid_before(by,id)
{
	new days = get_pcvar_num(p_Again),who = killer_of(by),today = get_systime() / 86400
	for(new i;i < W_PAID && days > 0;i++)
		if(g_Paid[id][i] == who && today - g_PaidDay[id][i] < days)
			return true

	return false
}

// he is paid for it now: the newest of the list
paid_now(by,id)
{
	new who = killer_of(by),at
	while(at < W_PAID - 1 && g_Paid[id][at] && g_Paid[id][at] != who)
		at++
	for(;at > 0;at--)
	{
		g_Paid[id][at] = g_Paid[id][at - 1]
		g_PaidDay[id][at] = g_PaidDay[id][at - 1]
	}
	g_Paid[id][0] = who
	g_PaidDay[id][0] = get_systime() / 86400
}

// The bounties on a player who was killed go to the player who did it, and are gone: 1 when there was one. A bot is paid nothing, and nobody twice for the same player within
// arp_h9_wanted_again days: the bounties stay then.
reward(by,id)
{
	new percent = get_pcvar_num(p_Reward),sum
	if(percent < 1 || !person(id) || !person(by) || !ARP_PlayerReady(by))
		return 0

	for(new i;i < W_SIDES;i++)
		if(g_Side[id][i])
			sum += g_Bounty[id][i]
	if(sum < 1)
		return 0

	if(paid_before(by,id))
	{
		ARP_ClientPrint(by,"You were paid for killing this player less than %d days ago: somebody else has to collect this bounty.",get_pcvar_num(p_Again))
		return 0
	}
	paid_now(by,id)

	for(new i;i < W_SIDES;i++)
	{
		g_Side[id][i] = 0
		g_Bounty[id][i] = 0
	}

	sum = sum * percent / 100
	new name[33],byname[33],authid[36],byauthid[36]
	get_user_name(id,name,32)
	get_user_name(by,byname,32)
	get_user_authid(id,authid,35)
	get_user_authid(by,byauthid,35)
	if(sum > 0)
		ARP_SetUserWallet(by,ARP_GetUserWallet(by) + sum)
	ARP_ClientPrint(by,"You collected the bounty of $%d on %s.",sum,name)
	ARP_ClientPrint(id,"%s collected the bounty of $%d on you: nobody has one on you any more.",byname,sum)
	ARP_Log("Wanted: ^"%s<%d><%s><>^" collected the bounty on ^"%s<%d><%s><>^" (money ^"%d^")",byname,get_user_userid(by),byauthid,name,get_user_userid(id),authid,sum)

	wanted_save(id)
	wanted_publish()

	return 1
}

// A Proletarian bot, or with arp_h9_wanted_civil_people 1 a Proletarian player whom nobody wanted when he died (was_wanted, taken before his
// bounties were paid out), was killed by a player: the faction that holds the town puts arp_h9_wanted_civil on him, whoever he is (his own side
// as arp_h9_wanted_own says, as for a blow on one of its own). Nobody does outside the
// towns, in a town the Proletarians hold, and in a siege, when citizens fight in the whole city (tsrp_roambots_insurgency).
// On an adventure map, with arp_h9_adventure_prole_stars 1, the Republic is that faction, and its own members are free of it (ARP_H9Ranks minds them); a mining map free for
// all too. free: the kill is free here by the mining map's rule, which spares a town's holder
civil_kill(by,id,bool:was_wanted,bool:free)
{
	new amount = get_pcvar_num(p_Civil),town[16]
	if(amount < 1 || ARP_H9_SideOf(id) != ARP_H9_TEAM_PROLETARIAN || (!is_user_bot(id) && (was_wanted || !get_pcvar_num(p_CivilPeople))) || defended(by,id))
		return
	if(get_pcvar_num(p_AdvStars) && adventure_map())
	{
		if(ARP_H9_SideOf(by) != ARP_H9_TEAM_MSR && !get_cvar_num("tsrp_roambots_insurgency"))
			bounty_add(by,ARP_H9_TEAM_MSR,amount,true)
		return
	}
	if(free || (!town_at(id,town,15) && !town_at(by,town,15)) || ARP_H9_SiegeOn(town) || get_cvar_num("tsrp_roambots_insurgency"))
		return

	bounty_add(by,ARP_H9_TownHolder(town),amount,true)
}

// msscript's citizens on foot (arp_h9_civilians): a player killed one at x y z. The faction that holds the town puts arp_h9_wanted_civil on him, whoever he is (his
// own side as arp_h9_wanted_own says, as for a blow on one of its own), and a member of the faction that holds it in peace killed an innocent (ARP_H9Ranks:
// his reputation, and a demotion after enough). Nobody minds it outside the towns, in a town in siege, or in an insurgency
public CmdCivilianKilled()
{
	new arg[16],Float:at[3]
	for(new i;i < 3;i++)
	{
		read_argv(i + 1,arg,15)
		at[i] = str_to_float(arg)
	}
	read_argv(4,arg,15)
	new by = str_to_num(arg)
	if(!get_pcvar_num(p_On) || !person(by))
		return PLUGIN_HANDLED

	new town[16]
	if(!civil_town(at,town,15) && !town_at(by,town,15))
		return PLUGIN_HANDLED
	if(ARP_H9_SiegeOn(town) || get_cvar_num("tsrp_roambots_insurgency"))
		return PLUGIN_HANDLED

	new holder = ARP_H9_TownHolder(town),side = ARP_H9_SideOf(by),amount = get_pcvar_num(p_Civil)
	// whoever he is, the Republic and the holder's own people too: bounty_add keeps the own side's rule (arp_h9_wanted_own), as for a blow on one of its own. None on a mining
	// map free for all; ARP_H9Ranks still hears of it, and minds it for the sides arp_h9_mining_ffa_ranks names
	if(amount > 0 && !h9_mining_ffa())
		bounty_add(by,holder,amount,true)
	if(side >= 1 && side != ARP_H9_TEAM_PROLETARIAN && holder == side && runs("ARP_H9Ranks.amxx") && callfunc_begin("H9Rank_Innocent","ARP_H9Ranks.amxx") == 1)
	{
		callfunc_push_int(by)
		callfunc_end()
	}

	return PLUGIN_HANDLED
}

// the town a point is in (ARP_SiegeDoors' zone boxes, as ARP_H9Guards asks), false: none
bool:civil_town(const Float:at[3],town[],len)
{
	town[0] = 0
	if(!runs("ARP_SiegeDoors.amxx") || callfunc_begin("SD_TownAtPoint","ARP_SiegeDoors.amxx") != 1)
		return false
	callfunc_push_float(at[0])
	callfunc_push_float(at[1])
	callfunc_push_float(at[2])
	callfunc_push_array(town,len + 1,true)
	callfunc_push_int(len)
	callfunc_end()

	return town[0] != 0
}

// ARP_H9Guards (callfunc): a player hurt (killed 0) or killed (1) a soldier of msscript's that stands for the side: a bounty with that side as for hurting or killing one of its
// members (arp_h9_wanted_hit, arp_h9_wanted_kill), with the same exceptions (a war between the two, his own side with arp_h9_wanted_own 0). 1 when the bounty went up
public H9Wanted_GuardBlow(by,side,killed)
{
	if(!get_pcvar_num(p_On) || !person(by) || !side_keeps(side) || h9_mining_free(ARP_H9_SideOf(by),side))
		return 0

	new was = bounty_of(by,side)
	bounty_add(by,side,get_pcvar_num(killed ? p_Kill : p_Hit))

	return bounty_of(by,side) > was ? 1 : 0
}

// msscript's salesmen (arp_h9_salesmen): a player killed one. The faction that holds the town wants him at once with five stars: the shop's property says the town, else the place he
// stands in. Nobody wants him for it outside the towns, in a town the Proletarians hold, or when he is of that faction and arp_h9_wanted_own is 0
public CmdSalesmanKilled()
{
	new arg[12]
	read_argv(1,arg,11)
	new npc = str_to_num(arg)
	read_argv(2,arg,11)
	new by = str_to_num(arg)
	if(!get_pcvar_num(p_On) || !person(by) || npc <= MaxClients || !pev_valid(npc) || !runs("ARP_Siege.amxx"))
		return PLUGIN_HANDLED

	new prop[64],town[16],name[33]
	pev(npc,pev_noise2,prop,63)
	new property = prop[0] ? ARP_PropertyMatch("",0,prop) : 0
	if((property < 1 || !ARP_H9_TownOfProperty(property,town,15)) && !town_at(by,town,15))
		return PLUGIN_HANDLED

	new side = ARP_H9_TownHolder(town),attack = get_pcvar_num(p_Attack)
	if(!side_keeps(side))
		return PLUGIN_HANDLED
	// one of the holder's own side kills the town's salesman in peace: an unlawful kill (ARP_H9Ranks), as a citizen's is
	if(ARP_H9_SideOf(by) == side && side != ARP_H9_TEAM_PROLETARIAN && !ARP_H9_SiegeOn(town) && !get_cvar_num("tsrp_roambots_insurgency")
	&& runs("ARP_H9Ranks.amxx") && callfunc_begin("H9Rank_Innocent","ARP_H9Ranks.amxx") == 1)
	{
		callfunc_push_int(by)
		callfunc_end()
	}
	// a mining map free for all: no bounty for it
	if(h9_mining_ffa())
		return PLUGIN_HANDLED
	if(attack < 1)
		attack = 1000

	new was = bounty_of(by,side)
	bounty_add(by,side,attack * 5 - was,true)
	if(bounty_of(by,side) > was)
	{
		new title[40],place[64]
		side_title(side,title,39)
		pev(npc,pev_noise1,name,32)
		ARP_H9_TownName(town,place,63)
		ARP_ClientPrint(by,"You killed %s in %s. %s wants you: five stars.",name,place[0] ? place : town,title)
	}

	return PLUGIN_HANDLED
}

// Whether he has a bounty on him with any side: whoever is wanted is never an innocent
bool:wanted_any(id)
{
	for(new i;i < W_SIDES;i++)
		if(g_Side[id][i] && g_Bounty[id][i] > 0)
			return true

	return false
}

// Whether he killed somebody innocent whom his faction protects: a Proletarian whom no side wants, in a town it holds that is not in siege (1), or with arp_h9_adventure_prole_kills 1 a
// Proletarian player whom no side wants, on an adventure map, by a member of the Republic or the Insurrection (2). 0: none
innocent_kill(by,id)
{
	new town[16],side = ARP_H9_SideOf(by)
	if(side < 1 || side == ARP_H9_TEAM_PROLETARIAN || ARP_H9_SideOf(id) != ARP_H9_TEAM_PROLETARIAN || (person(id) && wanted_any(id)) || defended(by,id))
		return 0
	if((town_at(id,town,15) || town_at(by,town,15)) && !ARP_H9_SiegeOn(town) && !get_cvar_num("tsrp_roambots_insurgency") && ARP_H9_TownHolder(town) == side)
		return 1

	return get_pcvar_num(p_AdvProle) && person(id) && (side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION) && adventure_map() ? 2 : 0
}

// an adventure map (adv_), ARP_Core's rule (H9_AdventureMap); this plugin runs there only while Apollo RP does (arp_h9_adventure 1)
bool:adventure_map()
{
	new map[64]
	get_mapname(map,63)

	return equali(map,"adv_",4) != 0
}

// ARP_H9Ranks (callfunc) hears of it while the bounties are still there
rank_kill(by,id)
{
	// asked before the call is opened: innocent_kill asks tsrp_roambots by callfunc itself, and one opened inside another is never closed
	new wanted = person(id) && bounty_of(id,ARP_H9_SideOf(by)) > 0 ? 1 : 0,innocent = innocent_kill(by,id)
	if(!runs("ARP_H9Ranks.amxx") || callfunc_begin("H9Rank_Kill","ARP_H9Ranks.amxx") != 1)
		return

	callfunc_push_int(by)
	callfunc_push_int(id)
	callfunc_push_int(wanted)
	callfunc_push_int(innocent)
	callfunc_end()
}

soldier_revenge(id)
{
	new who = pev(id,pev_dmg_inflictor)
	if(who <= get_maxplayers() || !pev_valid(who))
		return
	static mark[10]
	pev(who,pev_noise1,mark,9)
	new side = pev(who,pev_team)
	if(!equal(mark,"ms_guard") || !side_keeps(side) || !bounty_of(id,side))
		return

	new title[40]
	side_title(side,title,39)
	bounty_set(id,side,0)
	ARP_ClientPrint(id,"%s has had its revenge: its bounty on you is gone.",title)
	wanted_publish()
}

public EventDeath()
{
	new by = read_data(1),id = read_data(2)
	if(!get_pcvar_num(p_On) || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return
	new bool:was_wanted = wanted_any(id) // before a bounty on him is paid out below

	g_Held[id] = false
	g_HeldBy[id] = 0
	g_HeldLaw[id] = false

	// H9: one of msscript's soldiers killed him (ARP_H9Guards: noise1 ms_guard, team its side), which the death message names as nobody: the
	// blow's maker is his last damage's inflictor. As a bot of its faction, that faction's bounty on him is gone
	if((by < 1 || by > get_maxplayers()) && person(id))
		soldier_revenge(id)

	if(by < 1 || by > MAX_PLAYERS || by == id || !is_user_connected(by))
		return

	if(person(by))
		rank_kill(by,id)

	// a faction that had a bounty on one of its own does not mind his death
	new side = ARP_H9_SideOf(by),own = ARP_H9_SideOf(id),bool:outcast = person(id) && bounty_of(id,own) > 0
	if(!reward(by,id) && person(id) && bounty_of(id,side))
	{
		new title[40]
		side_title(side,title,39)
		bounty_set(id,side,0)
		ARP_ClientPrint(id,"%s has had its revenge: its bounty on you is gone.",title)
		wanted_publish()
	}

	// a mining map free for all: no bounty for the kill, but within one side (arp_h9_mining_ffa_teamkill), and for a Proletarian on an adventure map (civil_kill)
	new bool:free = h9_mining_free(side,own)
	if(person(by) && !outcast && !free)
		bounty_add(by,own,get_pcvar_num(p_Kill))
	if(person(by))
		civil_kill(by,id,was_wanted,free)
}

// ARP_JailMod: somebody cuffs a player (Data: him, who does it, 1 on or 0 off), or sends him to jail (who does it, him)
public EventCuffed(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS && Data[2] && Data[1] >= 1 && Data[1] <= MAX_PLAYERS)
	{
		H9Wanted_Crime(Data[1],Data[0],0,H9_CRIME_CUFF)
		g_HeldBy[Data[0]] = ARP_H9_SideOf(Data[1])
		g_HeldLaw[Data[0]] = H9Law_Town(Data[1],H9_LAW_IS,0) != 0
	}

	return PLUGIN_CONTINUE
}

public EventJail(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS && Data[1] >= 1 && Data[1] <= MAX_PLAYERS)
	{
		g_HeldBy[Data[1]] = ARP_H9_SideOf(Data[0])
		g_HeldLaw[Data[1]] = H9Law_Town(Data[0],H9_LAW_IS,0) != 0
	}

	return PLUGIN_CONTINUE
}

// whether a player is cuffed or in jail (ARP_JailMod)
restrained(id)
{
	if(!runs("ARP_JailMod.amxx") || callfunc_begin("H9_Restrained","ARP_JailMod.amxx") != 1)
		return 0

	callfunc_push_int(id)

	return callfunc_end()
}

// once a second: who is held and who has been let go, the sinking, and RCBot's two lists
public wanted_tick()
{
	new bool:on = get_pcvar_num(p_On) != 0,bool:sink,Float:now = get_gametime(),last = min(get_maxplayers(),MAX_PLAYERS)
	if(--g_SinkIn < 1)
	{
		g_SinkIn = W_SINK_EVERY
		sink = true
	}

	new step = (max(get_pcvar_num(p_Sink),0) * W_SINK_EVERY + 59) / 60
	for(new id = 1;id <= last;id++)
	{
		if(!person(id) || now - g_Joined[id] < W_SETTLE)
			continue

		if(is_user_alive(id))
		{
			new bool:held = restrained(id) != 0
			if(held && !g_Looked[id] && !g_HeldBy[id])
				g_HeldBy[id] = ARP_H9_TEAM_MSR          // he came back in the cuffs or the cell he left in: the Republic's, who keeps the jails

			if(g_Held[id] && !held)
			{
				if(on && bounty_of(id,g_HeldBy[id]))
				{
					wanted_clear(id)
					ARP_ClientPrint(id,"You have served your time: nobody has a bounty on you any more.")
				}
				g_HeldBy[id] = 0
				g_HeldLaw[id] = false
			}
			g_Held[id] = held
			g_Looked[id] = true
		}

		if(on && sink && step > 0)
			for(new i;i < W_SIDES;i++)
				if(g_Side[id][i])
					bounty_set(id,g_Side[id][i],g_Bounty[id][i] - step)
	}

	wanted_publish()
}

// RCBot's lists, written when they change: "<player>:<teams>" of those whom the patrols of a faction attack on sight (bit 0 the Republic's, bit 1 the Insurrection's), and the
// players nobody attacks: the held and the cloaked
wanted_publish()
{
	new list[512],spare[512],a,b,name[33],attack = get_pcvar_num(p_Attack),last = min(get_maxplayers(),MAX_PLAYERS)
	for(new id = 1;id <= last;id++)
	{
		if(!person(id))
			continue

		if(g_Held[id] || h9_cloaked(id))
		{
			b += formatex(spare[b],511 - b,"%s%d",b ? " " : "",id)
			continue
		}

		if(attack < 1 || !get_pcvar_num(p_On) || h9_cover(id,name,32))
			continue

		new teams = (bounty_of(id,ARP_H9_TEAM_MSR) >= attack ? 1 : 0) | (bounty_of(id,ARP_H9_TEAM_INSURRECTION) >= attack ? 2 : 0)
		if(teams)
			a += formatex(list[a],511 - a,"%s%d:%d",a ? " " : "",id,teams)
	}

	if(!equal(list,g_ForNow))
	{
		copy(g_ForNow,511,list)
		set_pcvar_string(p_For,list)
	}
	if(!equal(spare,g_SpareNow))
	{
		copy(g_SpareNow,511,spare)
		set_pcvar_string(p_Spare,spare)
	}
}

// ARP_H9Cloak (callfunc): somebody's cloak went on or off
public H9Wanted_Publish()
	wanted_publish()

// ARP_Core's plaque (callfunc): the bounty that the viewer's faction has on the player he looks at, 0 for none, for a disguised one and for a viewer of no faction
public H9Wanted_Seen(viewer,id)
{
	new name[33]
	if(!get_pcvar_num(p_On) || !person(id) || viewer < 1 || viewer > MAX_PLAYERS || !is_user_connected(viewer) || viewer == id || h9_cover(id,name,32))
		return 0

	new side = ARP_H9_SideOf(viewer)

	return side_keeps(side) ? bounty_of(id,side) : 0
}

// ARP_FactionMarks (callfunc): the stars, 0 to 5, that the members of this side see over a player's head: what their own faction wants him for. None over a disguised one
public H9Wanted_StarsFor(id,side)
{
	new name[33]
	if(!get_pcvar_num(p_On) || !person(id) || !side_keeps(side))
		return 0

	new bounty = bounty_of(id,side)

	return bounty < 1 || h9_cover(id,name,32) ? 0 : h9_stars(bounty,get_pcvar_num(p_Attack))
}

// The bounties on a player for a panel (callfunc): "side|faction|bounty|1 when its bots attack him on sight, else 0", side as ARP_H9_SideOf has it, a line for each, the largest first, at most W_ROWS. Returns the
// number of lines, 0 with the bounties off
public H9Wanted_List(id,text[],len)
{
	text[0] = 0
	if(!get_pcvar_num(p_On) || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0

	new rows,at,title[40],bool:told[W_SIDES]
	while(rows < W_ROWS)
	{
		new best = -1
		for(new i;i < W_SIDES;i++)
			if(g_Side[id][i] && !told[i] && (best < 0 || g_Bounty[id][i] > g_Bounty[id][best]))
				best = i

		if(best < 0)
			break

		told[best] = true
		side_title(g_Side[id][best],title,39)
		at += formatex(text[at],len - at,"%s%d|%s|%d|%d",rows ? "^n" : "",g_Side[id][best],title,g_Bounty[id][best],on_sight(g_Side[id][best],g_Bounty[id][best]) ? 1 : 0)
		rows++
	}

	return rows
}

public SayWanted(id,Mode,Args[])
{
	#pragma unused Mode,Args

	if(!get_pcvar_num(p_On))
	{
		ARP_ClientPrint(id,"Nobody keeps bounties on this server.")
		return PLUGIN_HANDLED
	}

	new any,title[40]
	for(new i;i < W_SIDES;i++)
		if(g_Side[id][i])
		{
			side_title(g_Side[id][i],title,39)
			ARP_ClientPrint(id,"%s has a bounty of $%d on you%s.",title,g_Bounty[id][i],on_sight(g_Side[id][i],g_Bounty[id][i]) ? ": its patrols attack you on sight" : "")
			any++
		}

	if(!any)
		ARP_ClientPrint(id,"Nobody has a bounty on you.")

	ARP_ClientPrint(id,"A faction puts one on who hurts or kills its people%s.",get_pcvar_num(p_Crime) > 0 ? ", cuffs, ties or gags them, takes things from them, or robs a shop or picks a lock in its towns" : "")

	return PLUGIN_HANDLED
}

// THE BLACK MARKET'S SERVICE (arp_h9_wanted_payoff 1): at a dealer (the names of arp_h9_law_dealers) a player pays off every bounty on him at once, for the sum of
// them all and arp_h9_wanted_payoff_pct (20) percent more. The wallet pays first, then the bank, as for /pay. ARP_NPCs shows the row and calls these two.
payoff_cost(id)
{
	new total
	for(new i;i < W_SIDES;i++)
		if(g_Side[id][i])
			total += g_Bounty[id][i]

	if(total < 1)
		return 0

	return max(floatround(float(total) * float(100 + max(get_pcvar_num(p_PayoffPct),0)) / 100.0,floatround_ceil),1)
}

bool:payoff_dealer(ent)
{
	new name[33],dealers[64]
	get_pcvar_string(p_Dealers,dealers,63)
	if(!dealers[0] || !pev_valid(ent))
		return false

	pev(ent,pev_noise1,name,32)

	return name[0] && containi(name,dealers) != -1
}

// what the dealer asks of him, 0 when he has none to offer: the switches are off, this is no dealer, or nobody has a bounty on him
public H9Wanted_PayOffCost(id,ent)
{
	if(!get_pcvar_num(p_On) || !get_pcvar_num(p_Payoff) || !person(id) || !payoff_dealer(ent))
		return 0

	return payoff_cost(id)
}

// 1 when every bounty on him is gone
public H9Wanted_PayOff(id,ent)
{
	new cost = H9Wanted_PayOffCost(id,ent)
	if(!cost)
	{
		ARP_ClientPrint(id,"Nobody has a bounty on you.")
		return 0
	}

	new wallet = ARP_GetUserWallet(id),bank = ARP_GetUserBank(id)
	if(cost > wallet + max(bank,0))
	{
		ARP_ClientPrint(id,"Paying off your bounties costs $%d, which you do not have.",cost)
		return 0
	}

	new cash = min(cost,max(wallet,0))
	ARP_SetUserWallet(id,wallet - cash)
	if(cost > cash)
		ARP_SetUserBank(id,bank - (cost - cash))

	for(new i;i < W_SIDES;i++)
		g_Side[id][i] = g_Bounty[id][i] = 0

	new name[33],authid[36]
	get_user_authid(id,authid,35)
	get_user_name(id,name,32)
	ARP_ClientPrint(id,"You paid $%d: nobody has a bounty on you any more.",cost)
	ARP_Log("Wanted: ^"%s<%d><%s><>^" paid off every bounty at a dealer (money ^"%d^")",name,get_user_userid(id),authid,cost)

	wanted_save(id)
	wanted_publish()

	return 1
}

public SayPay(id,Mode,Args[])
{
	#pragma unused Mode,Args

	new target,body
	get_user_aiming(id,target,body,W_REACH)
	if(!get_pcvar_num(p_On))
		ARP_ClientPrint(id,"Nobody keeps bounties on this server.")
	else if(target < 1 || target > MAX_PLAYERS || !is_user_alive(target) || !is_user_alive(id))
		ARP_ClientPrint(id,"Look at a member of the faction you want to pay.")
	else
		pay(id,target)

	return PLUGIN_HANDLED
}

// what the bounty of a faction costs him who pays it
price(id,side)
	return bounty_of(id,side) > 0 ? max(bounty_of(id,side) * max(get_pcvar_num(p_Pay),0) / 100,0) : 0

pay(id,target)
{
	new side = ARP_H9_SideOf(target),title[40],name[33]
	if(!bounty_of(id,side) || h9_cover(target,name,32))
	{
		ARP_ClientPrint(id,"His faction has no bounty on you.")
		return
	}

	side_title(side,title,39)
	new cost = price(id,side),wallet = ARP_GetUserWallet(id),bank = ARP_GetUserBank(id)
	if(cost > wallet + max(bank,0))
	{
		ARP_ClientPrint(id,"The bounty of %s costs $%d, which you do not have.",title,cost)
		return
	}

	new cash = min(cost,max(wallet,0))
	ARP_SetUserWallet(id,wallet - cash)
	if(cost > cash)
		ARP_SetUserBank(id,bank - (cost - cash))

	bounty_set(id,side,0)
	ARP_ClientPrint(id,"You paid $%d: %s has no bounty on you any more.",cost,title)

	if(person(target))
	{
		get_user_name(id,name,32)
		if(get_pcvar_num(p_Payee) && ARP_PlayerReady(target))
		{
			ARP_SetUserWallet(target,ARP_GetUserWallet(target) + cost)
			ARP_ClientPrint(target,"%s paid you the bounty of $%d that your faction had on him.",name,cost)
		}
		else
			ARP_ClientPrint(target,"%s paid the bounty of $%d that your faction had on him.",name,cost)
	}

	new authid[36]
	get_user_authid(id,authid,35)
	get_user_name(id,name,32)
	ARP_Log("Wanted: ^"%s<%d><%s><>^" paid the bounty of %s (money ^"%d^")",name,get_user_userid(id),authid,title,cost)

	wanted_save(id)
	wanted_publish()
}

// the context menu of the use key on a member of a faction that has a bounty on the player
public ARP_H9CtxBuild(id,target)
{
	new name[33]
	if(!get_pcvar_num(p_On) || h9_cover(target,name,32))
		return

	new side = ARP_H9_SideOf(target)
	if(!bounty_of(id,side))
		return

	new cost = price(id,side),note[34]
	formatex(note,33,"$%d",cost)
	if(cost > ARP_GetUserWallet(id) + max(ARP_GetUserBank(id),0))
		ARP_H9CtxAdd("Pay your bounty","CtxPay",false,"You do not have the money")
	else
		ARP_H9CtxAdd("Pay your bounty","CtxPay",true,note)
}

public CtxPay(id,target)
	pay(id,target)

public CmdWanted(id,level,cid)
{
	if(!ARP_CmdAccess(id,cid,2))
		return PLUGIN_HANDLED

	new arg[33],num[12]
	read_argv(1,arg,32)
	new player = cmd_target(id,arg,CMDTARGET_ALLOW_SELF)
	if(!player)
		return PLUGIN_HANDLED

	if(read_argc() > 3)
	{
		read_argv(2,num,11)
		new side = str_to_num(num)
		read_argv(3,num,11)
		if(!side_keeps(side))
		{
			console_print(id,"[ARP] %d is no faction that keeps bounties.",side)
			return PLUGIN_HANDLED
		}
		bounty_set(player,side,min(str_to_num(num),max(get_pcvar_num(p_Max),1)))
		wanted_publish()
	}

	new text[W_TEXT],name[33]
	wanted_text(player,text,W_TEXT - 1)
	get_user_name(player,name,32)
	console_print(id,"[ARP] %s: bounties %s, %s, loaded %d, held by %d.",name,text[0] ? text : "none",g_Held[player] ? "in custody" : "free",g_Loaded[player] ? 1 : 0,g_HeldBy[player])

	return PLUGIN_HANDLED
}

// --------------------------------------------------------------------------------------------------------------------------------------------- kept with the character

// "side:bounty", a space between
wanted_text(id,out[],len)
{
	new at
	out[0] = 0
	for(new i;i < W_SIDES;i++)
		if(g_Side[id][i])
			at += formatex(out[at],len - at,"%s%d:%d",at ? " " : "",g_Side[id][i],g_Bounty[id][i])

	new today = get_systime() / 86400,days = get_pcvar_num(p_Again)
	for(new i;i < W_PAID && at < len - 16;i++)
		if(g_Paid[id][i] && today - g_PaidDay[id][i] < days)
			at += formatex(out[at],len - at,"%sk%x:%d",at ? " " : "",g_Paid[id][i],g_PaidDay[id][i])
}

// what was kept, with what he has done since he joined added to it
wanted_take(id,const text[])
{
	new rest[W_TEXT],piece[24],left[12],right[12],paid
	arrayset(g_Paid[id],0,W_PAID)
	copy(rest,W_TEXT - 1,text)
	while(rest[0])
	{
		new carry[W_TEXT]
		strtok(rest,piece,23,carry,W_TEXT - 1,' ',1)
		copy(rest,W_TEXT - 1,carry)
		strtok(piece,left,11,right,11,':')
		if(left[0] == 'k')
		{
			if(paid < W_PAID)
			{
				g_Paid[id][paid] = strtol(left[1],_,16)
				g_PaidDay[id][paid++] = str_to_num(right)
			}
			continue
		}
		new side = str_to_num(left),amount = str_to_num(right)
		if(side_keeps(side) && amount > 0)
			bounty_set(id,side,bounty_of(id,side) + amount)
	}
}

// ARP has loaded the character: his row is asked for
public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(person(id) && !g_FfaTold[id] && h9_mining_ffa())
	{
		// once a map: a few seconds on, when his team has followed his job
		g_FfaTold[id] = true
		new user[1]
		user[0] = get_user_userid(id)
		remove_task(id + W_FFA_TASK)
		set_task(5.0,"ffa_tell",id + W_FFA_TASK,user,1)
	}
	if(!person(id) || ARP_SqlHandle() == Empty_Handle)
		return PLUGIN_CONTINUE

	// the character key; none for an authid ARP saves no character under
	new authid[36],key[72],query[160],data[3]
	get_user_authid(id,authid,35)
	wanted_clear(id)
	g_Loaded[id] = false
	g_Saved[id][0] = 0
	ARP_GetUserKey(id,g_CharKey[id],35)
	if(equal(g_CharKey[id],authid) && (containi(authid,"PENDING") != -1 || containi(authid,"LAN") != -1 || equali(authid,"STEAM_0:0") || containi(authid,"UNKNOWN") != -1))
		g_CharKey[id][0] = 0

	if(!g_CharKey[id][0])
		return PLUGIN_CONTINUE

	if(!g_TableMade)
	{
		g_TableMade = true
		ARP_CleverQuery(ARP_SqlHandle(),"DoneHandle","CREATE TABLE IF NOT EXISTS arp_h9_wanted (authid VARCHAR(36) NOT NULL PRIMARY KEY,bounties VARCHAR(160),updated INT(11))")
	}

	copy(key,71,g_CharKey[id])
	ARP_SqlEscape(key,71)
	formatex(query,159,"SELECT bounties FROM arp_h9_wanted WHERE authid='%s'",key)
	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = ++g_Seq[id]
	ARP_CleverQuery(ARP_SqlHandle(),"LoadHandle",query,data,3)

	return PLUGIN_CONTINUE
}

// the word that this mining map is free for all, and what his own side still minds there
public ffa_tell(const user[],task)
{
	new id = task - W_FFA_TASK
	if(!person(id) || get_user_userid(id) != user[0] || !h9_mining_ffa())
		return

	client_print(id,print_chat,"[ARP] A mining zone: no law here. Anyone can attack anyone.")

	new side = ARP_H9_SideOf(id),mind[96],bool:own = side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION || side > ARP_H9_SIDE_BASE
	if(own && get_cvar_num("arp_h9_mining_ffa_teamkill") >= 1)
		copy(mind,95,"harm to your own side")
	if((side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION) && get_cvar_num("arp_h9_ranks") >= 1 && (h9_mining_ranks_keep(side) || (get_pcvar_num(p_AdvProle) && adventure_map())))
	{
		if(mind[0])
			add(mind,95," and ")
		add(mind,95,"killing innocents")
	}
	if(mind[0])
		client_print(id,print_chat,"[ARP] Your own side still minds %s.",mind)
	if(side != ARP_H9_TEAM_MSR && get_pcvar_num(p_On) && get_pcvar_num(p_AdvStars) && get_pcvar_num(p_Civil) > 0 && adventure_map())
		client_print(id,print_chat,"[ARP] The Republic is still the law for the Proletarians: killing one puts its bounty on you.")
}

public LoadHandle(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(failstate != TQUERY_SUCCESS || errnum)
	{
		log_amx("[ARP] wanted: a character's bounties could not be read (%s).",error)
		return PLUGIN_CONTINUE
	}

	if(!is_user_connected(id) || get_user_userid(id) != data[1] || g_Seq[id] != data[2])
		return PLUGIN_CONTINUE

	new text[W_TEXT]
	if(SQL_NumResults(query) > 0)
		SQL_ReadResult(query,0,text,W_TEXT - 1)

	copy(g_Saved[id],W_TEXT - 1,text)
	g_Loaded[id] = true
	wanted_take(id,text)
	wanted_publish()

	return PLUGIN_CONTINUE
}

public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS)
		wanted_save(Data[0])

	return PLUGIN_CONTINUE
}

wanted_save(id)
{
	if(!g_CharKey[id][0] || !g_Loaded[id] || ARP_SqlHandle() == Empty_Handle)
		return

	new text[W_TEXT]
	wanted_text(id,text,W_TEXT - 1)
	if(equal(text,g_Saved[id]))
		return

	copy(g_Saved[id],W_TEXT - 1,text)

	new key[72],query[360]
	copy(key,71,g_CharKey[id])
	ARP_SqlEscape(key,71)
	formatex(query,359,"REPLACE INTO arp_h9_wanted (authid,bounties,updated) VALUES ('%s','%s',%d)",key,text,get_systime())
	ARP_CleverQuery(ARP_SqlHandle(),"DoneHandle",query)
}

public DoneHandle(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		log_amx("[ARP] wanted: a character's bounties could not be kept (%s).",error)

	return PLUGIN_CONTINUE
}

// ARP_H9Central (callfunc): a character's bounties as text for the central data, and back from it; an answer of the local table still on its way is ignored then
public H9Central_WantedGet(id,text[],len)
{
	text[0] = 0
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	wanted_text(id,text,len)

	return 1
}

public H9Central_WantedLoad(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	g_Seq[id]++
	wanted_clear(id)
	wanted_take(id,text)
	g_Loaded[id] = true
	wanted_publish()

	return 1
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------------ the law

// what the npcs.ini of this map and of the maps in arp_h9_law_maps say. Read at the first question of a map: every item and setting is there by then
law_load()
{
	if(g_LawRead)
		return

	g_LawRead = true
	g_Permitted = max(ARP_ItemByKey("Permitted License"),0)
	g_Restricted = max(ARP_ItemByKey("Restricted License"),0)

	law_shops(ARP_FileOpen("npcs.ini","r"))

	new list[128],carry[128],map[33],here[33],path[128]
	get_pcvar_string(p_Maps,list,127)
	get_mapname(here,32)
	while(list[0])
	{
		strtok(list,map,32,carry,127,';',1)
		copy(list,127,carry)
		trim(map)
		if(!map[0] || equali(map,here))
			continue

		get_configsdir(path,127)
		format(path,127,"%s/arp/maps/%s/npcs.ini",path,map)
		if(file_exists(path))
			law_shops(fopen(path,"r"))
		else
			log_amx("[WANTED] arp_h9_law_maps: there is no %s",path)
	}
}

// the class of each weapon in the gun shops of an npcs.ini, and who sells what
law_shops(file)
{
	if(!file)
		return

	new dealers[64],line[192],key[16],value[96],item[64],cost[16],class[8]
	new block[LAW_BLOCK],classes[LAW_BLOCK],n,bool:dealer
	get_pcvar_string(p_Dealers,dealers,63)
	while(!feof(file))
	{
		line[0] = 0
		fgets(file,line,191)
		trim(line)
		if(equali(line,"[END]",5))
		{
			for(new i;i < n;i++)
			{
				if(dealer)
					g_ItemDealer[block[i]] = true
				else
				{
					g_ItemShop[block[i]] = true
					if(classes[i] && (!g_ItemClass[block[i]] || classes[i] < g_ItemClass[block[i]]))
						g_ItemClass[block[i]] = classes[i]
				}
			}
			n = 0
			dealer = false
			continue
		}
		if(!line[0] || line[0] == ';' || line[0] == '/')
			continue

		key[0] = 0
		value[0] = 0
		parse(line,key,15,value,95)
		if(equali(key,"name"))
			dealer = dealers[0] && containi(value,dealers) != -1
		else if((equali(key,"sell") || equali(key,"addgun")) && n < LAW_BLOCK)
		{
			item[0] = 0
			cost[0] = 0
			class[0] = 0
			parse(value,item,63,cost,15,class,7)
			replace_all(item,63,"_"," ")

			new id = is_str_num(item) ? str_to_num(item) : ARP_ItemByKey(item)
			if(id < 1)
			{
				// as ARP_NPCs finds it: a part of the name is enough
				new found[1]
				ARP_FindItemId(item,found,1)
				id = found[0]
			}
			if(id < 1 || id >= LAW_ITEMS || !ARP_ValidItemId(id))
				continue

			block[n] = id
			classes[n] = 0
			if(equali(key,"addgun"))
				switch(str_to_num(class))
				{
					case 0: classes[n] = CLASS_PERMITTED
					case 1: classes[n] = CLASS_RESTRICTED
				}
			n++
		}
	}
	fclose(file)
}

// a question to ARP_TS about one number; 0 when it does not run
ask_ts(const func[],value)
{
	if(!runs("ARP_TS.amxx") || callfunc_begin(func,"ARP_TS.amxx") != 1)
		return 0

	callfunc_push_int(value)

	return callfunc_end()
}

gun_class(gun)
{
	new item = ask_ts("H9_WeaponItem",ask_ts("H9_WeaponKin",gun))
	if(item < 1)
		return CLASS_PROHIBITED

	if(item < LAW_ITEMS && g_ItemClass[item])
		return g_ItemClass[item]

	new name[33],desc[128],disposable
	ARP_GetItemInfo(item,name,32,desc,127,disposable)
	if(containi(desc,"Non-Restri") != -1)
		return CLASS_PERMITTED
	if(containi(desc,"Prohibited") != -1)
		return CLASS_PROHIBITED

	return CLASS_RESTRICTED
}

// whether a licence of his covers this weapon
bool:gun_covered(id,gun)
{
	new item = ask_ts("H9_WeaponItem",ask_ts("H9_WeaponKin",gun))
	if(item > 0 && named(item,p_Contraband))
		return false
	// arp_h9_law_tools: a tool (the Mining Laser) needs no licence
	if(item > 0 && named(item,p_LawTools))
		return true

	new class = gun_class(gun)
	if(class == CLASS_PROHIBITED)
		return false
	if(g_Restricted && ARP_GetUserItemNum(id,g_Restricted) > 0)
		return true

	return class == CLASS_PERMITTED && g_Permitted && ARP_GetUserItemNum(id,g_Permitted) > 0
}

gun_name(gun,out[],len)
{
	new item = ask_ts("H9_WeaponItem",ask_ts("H9_WeaponKin",gun))
	if(item > 0)
		ARP_GetItemName(item,out,len)
	else
		copy(out,len,"a weapon")
}

// contraband: only the black market has it, or its name is on the list, or ARP_H9Mining says it is (a smuggled crystal, Spice)
bool:contraband(item)
	return (item < LAW_ITEMS && g_ItemDealer[item] && !g_ItemShop[item]) || named(item,p_Contraband) || mine_ask("H9Mine_Contraband",item) > 0

// ARP_H9Mining (callfunc) about one of its items: whether it is contraband, or what a search fines for each unit of it (0: arp_h9_law_fine for each piece, as anything else)
mine_ask(const func[],item)
{
	if(item < 1 || !runs("ARP_H9Mining.amxx") || callfunc_begin(func,"ARP_H9Mining.amxx") != 1)
		return 0

	callfunc_push_int(item)

	return callfunc_end()
}

// ARP_H9Ships (callfunc): whether an item is contraband; 0 for a number that is no item
public H9Law_Contraband(item,unused)
{
	#pragma unused unused

	if(item < 1 || !ARP_ValidItemId(item))
		return 0

	law_load()

	return contraband(item) ? 1 : 0
}

// whether the name of an item has one of the pieces in it that a setting lists, ";" between
bool:named(item,setting)
{
	new list[256],carry[256],piece[33],name[64]
	get_pcvar_string(setting,list,255)
	ARP_GetItemName(item,name,63)
	while(list[0])
	{
		strtok(list,piece,32,carry,255,';')
		copy(list,255,carry)
		trim(piece)
		if(piece[0] && containi(name,piece) != -1)
			return true
	}

	return false
}

// tsrp_roambots (callfunc): whether he is cuffed or in jail
public H9Law_Restrained(id,unused)
{
	#pragma unused unused

	return id >= 1 && id <= MAX_PLAYERS && g_Held[id] ? 1 : 0
}

// tsrp_roambots (callfunc): the side somebody is taken for, as ARP_H9_SideOf has it; who is disguised, the side he passes for, and with real 1 his own
public H9Law_Side(id,real)
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0

	new name[33],cover = real ? 0 : h9_cover(id,name,32)

	return cover ? cover : ARP_H9_SideOf(id)
}

// tsrp_roambots (callfunc): whether the soldiers of the Republic (side 1) or the Insurrection (2) attack this player on sight, held or not: they neither stop nor search him then
public H9Law_OnSight(id,side)
{
	new name[33]

	return person(id) && get_pcvar_num(p_On) && on_sight(side,bounty_of(id,side)) && !h9_cover(id,name,32) ? 1 : 0
}

// tsrp_roambots (callfunc): the stars of the Republic (side 1) or the Insurrection (2) on a player, as the WANTED panel shows them, as far as its bots may act on them: 0 while the
// bounties are off, with arp_h9_wanted_attack 0, and for who is cuffed, in jail or disguised, whom they do not attack on sight either
public H9Law_Stars(id,side)
{
	new attack = get_pcvar_num(p_Attack),name[33]
	if(!person(id) || !get_pcvar_num(p_On) || attack < 1 || (side != ARP_H9_TEAM_MSR && side != ARP_H9_TEAM_INSURRECTION))
		return 0

	new bounty = bounty_of(id,side)

	return bounty < 1 || g_Held[id] || restrained(id) || h9_cover(id,name,32) ? 0 : h9_stars(bounty,attack)
}

// tsrp_roambots (callfunc): whether a patrol of law, the Republic (1, or 0) or the Insurrection (2), may stop this player: of neither of the two, by what he is and by what he
// passes for, not held already, and not one it attacks on sight
public H9Law_Subject(id,law)
{
	if(!person(id) || !is_user_alive(id) || !ARP_PlayerReady(id) || g_Held[id] || restrained(id))
		return 0

	new side = H9Law_Side(id,0)
	if(!side || side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION)
		return 0

	new attack = get_pcvar_num(p_Attack)

	return get_pcvar_num(p_On) && attack > 0 && bounty_of(id,law ? law : ARP_H9_TEAM_MSR) >= attack ? 0 : 1
}

// tsrp_roambots (callfunc): the weapon a Proletarian has in his hands that no licence of his covers, for a patrol of law (H9Law_Subject); 0 for none
public H9Law_Drawn(id,law)
{
	law_load()
	if(!H9Law_Subject(id,law))
		return 0

	new name[33],cover = h9_cover(id,name,32)
	if((cover ? cover : ARP_H9_TeamOf(id)) != ARP_H9_TEAM_PROLETARIAN)
		return 0

	new clip,ammo,mode,extra,gun = ts_getuserwpn(id,clip,ammo,mode,extra)

	return gun > 0 && gun < LAW_GUNS && gun != TSW_KUNG_FU && !gun_covered(id,gun) ? gun : 0
}

// tsrp_roambots (callfunc): a patrol's cuffs on him and off again
public H9Law_Cuff(id,on)
{
	if(id < 1 || id > MAX_PLAYERS || !runs("ARP_JailMod.amxx") || callfunc_begin("H9_CuffSet","ARP_JailMod.amxx") != 1)
		return 0

	callfunc_push_int(id)
	callfunc_push_int(on)
	new done = callfunc_end()
	if(done)
	{
		// not an arrest: a bounty is not served by it
		g_Held[id] = on != 0
		g_HeldBy[id] = 0
		g_HeldLaw[id] = false
		wanted_publish()
	}

	return done
}

// the fine: from the wallet, then from the bank, which may go below zero
fine(id,amount)
{
	new cash = min(amount,max(ARP_GetUserWallet(id),0))
	if(cash > 0)
		ARP_SetUserWallet(id,ARP_GetUserWallet(id) - cash)
	if(amount > cash)
		ARP_SetUserBank(id,ARP_GetUserBank(id) - (amount - cash))
}

law_log(id,const what[],amount)
{
	new name[33],authid[36]
	get_user_name(id,name,32)
	get_user_authid(id,authid,35)
	ARP_Log("Law: ^"%s<%d><%s><>^" %s (fine ^"%d^")",name,get_user_userid(id),authid,what,amount)
}

// how many of each TS weapon he has, in the inventory and on him
law_guns(id,guns[LAW_GUNS])
{
	arrayset(guns,0,LAW_GUNS)
	if(!runs("ARP_TS.amxx") || callfunc_begin("H9_GunCount","ARP_TS.amxx") != 1)
		return

	callfunc_push_int(id)
	callfunc_push_array(guns,LAW_GUNS)
	callfunc_push_int(LAW_GUNS)
	callfunc_end()
	guns[LAW_CASE] = 0
}

// one weapon is taken from him: 1 when he had it
law_gun_take(id,gun)
{
	if(!runs("ARP_TS.amxx") || callfunc_begin("H9_GunTake","ARP_TS.amxx") != 1)
		return 0

	callfunc_push_int(id)
	callfunc_push_int(gun)

	return callfunc_end()
}

// all he has of an item is taken from him; how many went. The rounds and the attachments ARP_H9Guns keeps for a stored weapon go with it.
law_item_take(id,item,num)
{
	if(runs("ARP_H9Guns.amxx") && callfunc_begin("H9Guns_Gone","ARP_H9Guns.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_int(item)
		callfunc_end()
	}
	ARP_SetUserItemNum(id,item,0)

	return max(num - ARP_GetUserItemNum(id,item),0)
}

// one more thing that was found, for the line he is told; a line that is full is told first
law_found(id,text[192],num,const name[],bool:take)
{
	new piece[80]
	formatex(piece,79,"%d x %s",num,name)
	if(text[0] && strlen(text) + strlen(piece) > LAW_LINE)
	{
		ARP_ClientPrint(id,"%s: %s.",take ? "Taken from you" : "Not allowed",text)
		text[0] = 0
	}
	if(text[0])
		add(text,191,", ")
	add(text,191,piece)
}

// He is searched for each weapon no licence of his covers and for contraband, in the inventory and on him: fined for each piece and, with take, it is taken from him.
// The fine; 0 when nothing was found; -1 when something was taken and arp_h9_law_fine is 0.
law_search(id,bool:take)
{
	law_load()
	new guns[LAW_GUNS],found,name[64],text[192],num,gun,unit,each,units

	// the items first when they are taken: gear that he wields goes out of his hands with its item, so what is on him after that is no item
	if(!take)
		law_guns(id,guns)

	for(new item = 1;ARP_ValidItemId(item);item++)
	{
		num = ARP_GetUserItemNum(id,item)
		if(num < 1 || item == g_Permitted || item == g_Restricted)
			continue

		gun = ask_ts("H9_WeaponOfItem",item)
		if(gun ? (!take || gun_covered(id,gun)) : !contraband(item))
			continue

		ARP_GetItemName(item,name,63)
		if(take)
			num = law_item_take(id,item,num)
		if(num < 1)
			continue

		// what ARP_H9Mining fines by the unit is fined so, the whole stack, and not by the piece
		if(!gun && (unit = mine_ask("H9Mine_Fine",item)) > 0)
		{
			each += unit * num
			units += num
		}
		else
			found += num
		law_found(id,text,num,name,take)
	}

	if(take)
		law_guns(id,guns)

	for(gun = 1;gun < LAW_GUNS;gun++)
	{
		num = guns[gun]
		if(num < 1 || gun_covered(id,gun))
			continue

		if(take)
		{
			num = 0
			while(num < guns[gun] && law_gun_take(id,gun))
				num++
			if(!num)
				continue
		}

		found += num
		gun_name(gun,name,63)
		law_found(id,text,num,name,take)
	}

	if(!found && !each)
		return 0

	new amount = found * max(get_pcvar_num(p_Fine),0) + each
	if(amount > 0)
		fine(id,amount)

	if(!take)
	{
		if(amount > 0)
			ARP_ClientPrint(id,"You were fined $%d: %s.",amount,text)
	}
	else if(amount > 0)
		ARP_ClientPrint(id,"Taken from you: %s. You were fined $%d.",text,amount)
	else
		ARP_ClientPrint(id,"Taken from you: %s.",text)

	if(take || amount > 0)
	{
		new what[96]
		formatex(what,95,take ? "was searched by a patrol, which took %d of his things" : "was searched by a patrol, which found %d things",found + units)
		law_log(id,what,amount)
	}

	if(take)
		ARP_SaveUser(id)

	return amount > 0 ? amount : take ? -1 : 0
}

// tsrp_roambots (callfunc): a patrol searches him. The answer is law_search's.
public H9Law_Search(id,unused)
{
	#pragma unused unused

	if(!person(id) || !ARP_PlayerReady(id))
		return 0

	law_contraband_bounty(id,law_side_here(id),0)
	return law_search(id,get_pcvar_num(p_Take) > 0)
}

// the pieces of contraband he carries (not the weapons a licence would cover: those are law_search's)
law_contraband_on(id)
{
	law_load()
	new n,num
	for(new item = 1;ARP_ValidItemId(item);item++)
	{
		num = ARP_GetUserItemNum(id,item)
		if(num < 1 || item == g_Permitted || item == g_Restricted || ask_ts("H9_WeaponOfItem",item) || !contraband(item))
			continue
		n += num
	}
	return n
}

// the side whose law runs where he stands: the town's holder, else the Republic
law_side_here(id)
{
	new town[16],side
	if(town_at(id,town,15))
		side = ARP_H9_TownHolder(town)
	return side_keeps(side) ? side : ARP_H9_TEAM_MSR
}

// arp_h9_law_contraband_stars: a search that finds contraband on him puts that many stars of a bounty with the side on him (by: who searched, 0 a patrol)
law_contraband_bounty(id,side,by)
{
	new stars = get_pcvar_num(p_LawStars),attack = max(get_pcvar_num(p_Attack),1),now = get_systime()
	if(stars < 1 || !side_keeps(side) || now - g_LawStarAt[id] < 60)
		return
	new found = law_contraband_on(id)
	if(found < 1)
		return

	g_LawStarAt[id] = now
	new was = bounty_of(id,side)
	bounty_add(id,side,stars * attack,true)
	if(bounty_of(id,side) <= was)
		return
	new title[40]
	side_title(side,title,39)
	ARP_ClientPrint(id,"Contraband was found on you. %s wants you: %d star%s more.",title,stars,stars == 1 ? "" : "s")
	if(by && by != id && is_user_connected(by))
	{
		new name[33]
		get_user_name(id,name,32)
		ARP_ClientPrint(by,"Contraband found on %s: %s wants them now.",name,title)
	}
}

// ARP_Inventory's Player_Search: a member of the side that holds the town where the searched one stands, in peace, finds his contraband as a patrol would
public EventSearch(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new by = Data[0],id = Data[1],town[16]
	if(by < 1 || by > MAX_PLAYERS || id < 1 || id > MAX_PLAYERS || !person(id) || !ARP_PlayerReady(id) || !town_at(id,town,15))
		return PLUGIN_CONTINUE
	new side = ARP_H9_SideOf(by)
	if(side == ARP_H9_TEAM_PROLETARIAN || side != ARP_H9_TownHolder(town) || ARP_H9_SiegeOn(town) || !side_keeps(side))
		return PLUGIN_CONTINUE

	law_contraband_bounty(id,side,by)
	if(get_pcvar_num(p_LawSeize) > 0)
	{
		new fine = law_search(id,get_pcvar_num(p_Take) > 0)
		if(fine != 0 && by != id)
		{
			new name[33]
			get_user_name(id,name,32)
			ARP_ClientPrint(by,fine > 0 ? "%s is fined $%d for what the law forbids." : "What the law forbids is taken from %s.",name,fine)
		}
	}
	return PLUGIN_CONTINUE
}

// tsrp_roambots (callfunc): a patrol has cuffed him for the weapon it saw in his hands. With arp_h9_law_take 1 he is searched, and so a weapon he has put away since is found;
// with 0 it takes that weapon alone, if he still carries it. The answer is law_search's.
public H9Law_Seize(id,gun)
{
	if(!person(id) || !ARP_PlayerReady(id))
		return 0

	law_contraband_bounty(id,law_side_here(id),0)
	if(get_pcvar_num(p_Take) > 0)
		return law_search(id,true)

	// a weapon a licence of his covers, or a tool (arp_h9_law_tools), is never seized
	if(gun < 1 || gun >= LAW_GUNS || gun_covered(id,gun))
		return 0

	new name[64]
	gun_name(gun,name,63)
	if(!law_gun_take(id,gun))
		return 0

	new amount = max(get_pcvar_num(p_Fine),0)
	fine(id,amount)
	ARP_ClientPrint(id,"Your weapon was seized (%s), and you were fined $%d.",name,amount)
	law_log(id,"had a weapon seized by a patrol",amount)

	return amount > 0 ? amount : -1
}
