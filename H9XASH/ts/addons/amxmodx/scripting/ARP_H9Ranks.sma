#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <sqlx>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9MiningMaps>
#include <ApolloRP_H9Pay>
#include <ApolloRP_H9Cover>
#include <ApolloRP_H9Ctx>
#include <h9_vgui>
#include <ApolloRP_H9Siege>
#include <ApolloRP_Zone>
#define ARPVGUI_PAGED
#include <ApolloRP_VGui>
#include <ApolloRP_H9Treasury>
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)

// H9: ARP_H9Ranks -- the reputation of a character with the Republic and with the Insurrection, and the ranks it opens at their recruiters (arp_h9_ranks; docs\ARP_FACTIONS.txt).
//
// A member of either side gains reputation with it by killing who it wants, and the members and soldiers of the factions it is at war with. ranks.ini says which jobs a recruiter offers
// and the reputation each needs. A superior or an administrator promotes as before; those ranks need no reputation.
//
// Who guards a town loses reputation when he kills somebody innocent there: a Proletarian, player or bot, whom his faction does not want, in a town it holds and that is not in siege
// (a Proletarian player only with arp_h9_ranks_prole_kills 1; the holder of an office no recruiter gives, one not in ranks.ini, never)
// (ARP_H9Wanted decides that, H9Rank_Kill). Every arp_h9_ranks_strikes of them cost him a rank, the lowest rank his place: he is dismissed, and this side's recruiters do not take him back
// for arp_h9_ranks_days days. The count begins again when he has killed no innocent for that many days.
//
// With arp_h9_ranks_remove 1 a member removes one of a lower rank from his side with the menu of the use key (ARP_H9CtxBuild). The removed one keeps his reputation, and this side's
// recruiters do not take him back for arp_h9_ranks_removed days.
//
// With arp_h9_ranks_officers 1 an officer, whose rank is above every one that a recruiter gives (from the Republic's Captain and the Insurrection's Raid Captain on), promotes a member below him to any rank below his own, demotes
// him to any lower one, or removes him, wherever both are: /members, /menu, and the faction window and menu (ARP_H9Factions asks H9Rank_Officer and opens it with H9Rank_Members).
//
// H9Rank_Join says whether a side takes a player in, and if not why: the recruiters, the list and the window ask it.
//
// TEAM KILLS (arp_h9_forgive 1). A player of a side (the Republic, the Insurrection, or a faction of players; never the Proletarians) killed by another player of the same side, neither a
// bot, on a roleplay map with team play, is asked "<killer> killed you. Do you forgive them?" (an H9 panel, the text menu on any other game: ApolloRP_VGui.inc). Yes: nothing happens, and the
// killer is told. No: the side wants the killer with arp_h9_forgive_stars stars (ARP_H9Wanted, H9Wanted_SideStars), and for the Republic and the Insurrection it is one unlawful kill, as an
// innocent is (strike: reputation, the notice, a rank every arp_h9_ranks_strikes; with arp_h9_ranks 1, and never for an office no recruiter gives). No answer in arp_h9_forgive_time seconds,
// or the victim leaves: arp_h9_forgive_timeout decides (0 forgives, 1 does not). One question at a time; more team kills wait their turn. A victim his own side wants is not asked.
//
// MINING MAPS (arp_h9_mining_ffa 1; configs\arp\mining_maps.ini, include\ApolloRP_H9MiningMaps.inc). An innocent there, of a town or one of msscript's citizens and salesmen, costs only
// a member of a side arp_h9_mining_ffa_ranks names (stock "msr": the Republic). A team kill keeps its question with arp_h9_mining_ffa_teamkill 1 (stock); with 0 nobody is asked there.
// A Proletarian player killed on an adventure map (ARP_H9Wanted's arp_h9_adventure_prole_kills 1: innocent 2) costs as an innocent of a town does, on a mining map too.
//
// It is kept with the character: in the table arp_h9_ranks of the server, or with its central data (H9Central_RankGet, H9Central_RankLoad).

#define RK_MAX     64           // lines of ranks.ini
#define RK_OFFMAX  32           // ... and its lines of officers
#define RK_SIDES   2            // the Republic 1, the Insurrection 2: ARP_H9_SideOf's numbers
#define RK_VICTIMS 8            // the players whose death last counted, for arp_h9_ranks_again
#define RK_TEXT    224
#define RK_MOST    500
#define RK_DAYS    1000         // the longest time a side does not take somebody back

enum _:RANK
{
	RK_SIDE,
	RK_NEED,
	RK_JOB[33],
	RK_LADDER[33]           // on a line that begins a ladder: its name, or nothing
}

new g_Rank[RK_MAX][RANK],g_Ranks
new g_OffName[RK_OFFMAX][33],g_OffSide[RK_OFFMAX],g_OffNum      // the officers of ranks.ini, the lowest of each side first

new p_On
new p_Wanted
new p_RepMutant
new p_RepMutants
new g_Mutants[MAX_PLAYERS + 1]                 // the mutants he has killed since his last reputation for them
new p_RepBoss
new p_KillXp
new p_KillXpLevel
new p_KillXpAgain
new Trie:g_KillXp                                // "<who killed> <whom>": when that kill last gave experience on this map (get_systime)
new p_Enemy
new p_Bot
new p_Again
new p_Civil
new p_Strikes
new p_Days
new p_ProleKills
new p_Window
new p_Remove
new p_Removed
new p_Officers
new p_Fine

new g_Rep[MAX_PLAYERS + 1][RK_SIDES + 1]
new g_Strikes[MAX_PLAYERS + 1][RK_SIDES + 1]
new g_StrikeAt[MAX_PLAYERS + 1][RK_SIDES + 1]           // when he last killed an innocent (get_systime)
new g_Until[MAX_PLAYERS + 1][RK_SIDES + 1]              // the recruiters do not take him back before this
new g_Why[MAX_PLAYERS + 1][RK_SIDES + 1]                // and why: JOIN_DISMISSED or JOIN_REMOVED
new g_Victim[MAX_PLAYERS + 1][RK_VICTIMS]
new g_VictimAt[MAX_PLAYERS + 1][RK_VICTIMS]             // in minutes of get_systime

new g_CharKey[MAX_PLAYERS + 1][36]
new bool:g_Loaded[MAX_PLAYERS + 1]
new g_Saved[MAX_PLAYERS + 1][RK_TEXT]
new g_Seq[MAX_PLAYERS + 1]
new bool:g_TableMade

new g_MenuSide[MAX_PLAYERS + 1]
new Float:g_MenuFrom[MAX_PLAYERS + 1][3]                // where he stood when the list was opened: it is a recruiter's

// what keeps a player from joining a side
enum
{
	JOIN_FREE,
	JOIN_DISMISSED,         // for killing innocents
	JOIN_REMOVED,           // by a higher rank
	JOIN_BARRED             // by ARP_H9Central
}

#define ASK_TIME 20.0           // seconds the question before a removal stands

new g_AskMenu[] = "ARP_H9RankRemove"
new g_AskTarget[MAX_PLAYERS + 1]                        // whom he is asked about, his userid, the side and until when
new g_AskUser[MAX_PLAYERS + 1]
new g_AskSide[MAX_PLAYERS + 1]
new Float:g_AskTill[MAX_PLAYERS + 1]

// an officer's menus: whom they are about, his userid, and the rank he falls to (0: he is removed)
new g_OffTarget[MAX_PLAYERS + 1]
new g_OffUser[MAX_PLAYERS + 1]
new g_OffJob[MAX_PLAYERS + 1]
new bool:g_OffUp[MAX_PLAYERS + 1]                       // ... or rises to
new g_FinedAt[MAX_PLAYERS + 1]                          // when an officer's demotion last cost him a fine (get_systime)

// team kills that wait for their victim's answer (arp_h9_forgive): the killer's userid, his name and the side, the first one the question that is up
#define FG_QUEUE   8            // the team kills of one victim that wait; one more is decided at once, as an unanswered one is
#define FG_TASK    42800        // the task that ends the question: this plus the victim
new p_Forgive
new p_ForgiveAdv
new p_ForgiveTime
new p_ForgiveTimeout
new p_ForgiveStars
new g_FgMenu[] = "ARP_H9RankForgive"
new g_FgUser[MAX_PLAYERS + 1][FG_QUEUE]
new g_FgSide[MAX_PLAYERS + 1][FG_QUEUE]
new g_FgName[MAX_PLAYERS + 1][FG_QUEUE][33]
new g_FgNum[MAX_PLAYERS + 1]
new bool:g_FgUp[MAX_PLAYERS + 1]                        // the question about the first one is up

enum _:WIN
{
	W_FLAGS,
	W_REP,
	W_OWN,
	W_STRIKES,
	W_EVERY,
	W_WHY,
	W_HOURS,
	W_JOB
}

new g_MsgRank                                           // H9RankWin
new bool:g_WinUp[MAX_PLAYERS + 1]
new g_WinWas[MAX_PLAYERS + 1][WIN]                      // what his window shows
new Float:g_WinCmd[MAX_PLAYERS + 1]

public plugin_natives()
	set_native_filter("ARP_H9CtxFilter")

public plugin_precache()
	arpvgui_precache()

public plugin_init()
{
	arpvgui_init("arprank")
	ARP_RegisterPlugin("H9 Ranks","1.0","H9","Reputation with the Republic and the Insurrection, and the ranks it opens")

	p_On = register_cvar("arp_h9_ranks","0")
	// the reputation for killing a player the faction wants, a player of a faction it is at war with, and a soldier of one
	p_Wanted = register_cvar("arp_h9_ranks_wanted","5")
	p_Enemy = register_cvar("arp_h9_ranks_enemy","5")
	p_Bot = register_cvar("arp_h9_ranks_soldier","1")
	// the reputation for killing a mutant, and a boss (a mini-boss its killer, the final boss everyone in play), msscript's word
	p_RepMutant = register_cvar("arp_h9_ranks_mutant","0")
	// how many mutants he kills for it, counted while he is on the map
	p_RepMutants = register_cvar("arp_h9_ranks_mutant_kills","1")
	p_RepBoss = register_cvar("arp_h9_ranks_boss","0")
	register_srvcmd("arp_h9_mutant_killed","CmdMutantKilled")
	// the experience for killing a player, in the skill of the weapon (msscript_kill_xp): so much (0: none), so much more for each level of his, and
	// the minutes in which the same player gives it once
	p_KillXp = register_cvar("arp_h9_kill_xp","0")
	p_KillXpLevel = register_cvar("arp_h9_kill_xp_level","50")
	p_KillXpAgain = register_cvar("arp_h9_kill_xp_again","30")
	g_KillXp = TrieCreate()
	register_event("DeathMsg","EventKillXp","a")
	// the minutes in which the same player counts once
	p_Again = register_cvar("arp_h9_ranks_again","1440")
	// innocents in a town of one's own: the reputation each costs, how many cost a rank (0: none do), the days a dismissed member is not taken back
	p_Civil = register_cvar("arp_h9_ranks_innocent","5")
	p_Strikes = register_cvar("arp_h9_ranks_strikes","3")
	p_Days = register_cvar("arp_h9_ranks_days","3")
	// 1: a Proletarian player killed as an innocent costs reputation and counts towards a demotion as a citizen of msscript does; 0: he does not
	p_ProleKills = register_cvar("arp_h9_ranks_prole_kills","1")
	// 1: the ranks open as a window in a game that draws it. 0: the menu
	p_Window = register_cvar("arp_h9_ranks_window","0")
	// 1: a higher rank removes a lower one from his side with the use key's menu; the days in which the side's recruiters do not take the removed one back
	p_Remove = register_cvar("arp_h9_ranks_remove","0")
	p_Removed = register_cvar("arp_h9_ranks_removed","7")
	// 1: an officer, above every rank that a recruiter gives, demotes and removes the members below him with /members and the faction window
	p_Officers = register_cvar("arp_h9_ranks_officers","0")
	// the percent of his bank that a demotion or a dismissal costs; the fine goes to the treasury of a town of the side (0: no fine)
	p_Fine = register_cvar("arp_h9_ranks_fine","0")
	register_menucmd(register_menuid(g_AskMenu),MENU_KEY_1|MENU_KEY_2,"RemoveAnswer")
	// 1: a player killed by one of his own side is asked whether he forgives it; no answer in so many seconds (10 to 600), or he leaves: 0 forgives, 1 does not; the stars of a kill not forgiven
	p_Forgive = register_cvar("arp_h9_forgive","0")
	// 1: the question is asked on adventure maps (adv_) too, mining maps among them, where the sides of team play are (arp_h9_adventure_teams). 0: on roleplay maps alone
	p_ForgiveAdv = register_cvar("arp_h9_forgive_adventure","1")
	p_ForgiveTime = register_cvar("arp_h9_forgive_time","60")
	p_ForgiveTimeout = register_cvar("arp_h9_forgive_timeout","0")
	p_ForgiveStars = register_cvar("arp_h9_forgive_stars","5")
	register_menucmd(register_menuid(g_FgMenu),MENU_KEY_1|MENU_KEY_2,"ForgiveAnswer")
	register_event("DeathMsg","EventTeamKill","a")
	g_MsgRank = engfunc(EngFunc_RegUserMsg,"H9RankWin",-1)
	register_clcmd("h9rank","CmdRankWindow")

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	ARP_RegisterEvent("Menu_Display","EventMenu")
	ARP_RegisterChat("/rank","SayRank","- says your reputation with your faction and what the next rank needs")

	ARP_RegisterChat("/members","SayMembers","- for officers of the Republic and the Insurrection: promote, demote or remove a member")

	ranks_read()
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	pause("d")
}

public client_putinserver(id)
	rank_clear(id)

public client_disconnected(id)
{
	forgive_leave(id)
	win_shut(id,false)
	rank_clear(id)
}

rank_clear(id)
{
	g_Mutants[id] = 0
	win_shut(id,true)
	g_Seq[id]++
	g_Loaded[id] = false
	g_CharKey[id][0] = 0
	g_Saved[id][0] = 0
	g_MenuSide[id] = 0
	g_AskTarget[id] = 0
	g_OffTarget[id] = 0
	g_FinedAt[id] = 0
	g_FgNum[id] = 0
	g_FgUp[id] = false
	remove_task(id + FG_TASK)
	rank_zero(id)
}

rank_zero(id)
{
	for(new side;side <= RK_SIDES;side++)
	{
		g_Rep[id][side] = 0
		g_Strikes[id][side] = 0
		g_StrikeAt[id][side] = 0
		g_Until[id][side] = 0
		g_Why[id][side] = 0
	}
	arrayset(g_Victim[id],0,RK_VICTIMS)
	arrayset(g_VictimAt[id],0,RK_VICTIMS)
}

bool:person(id)
	return id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id)

// a plugin that is in the list and runs. A call into one that did not load would end the caller's function
bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,15)

	return bool:(equal(status,"running") || equal(status,"debug"))
}

// what a public function of another plugin answers for a player, 0 when it is not there. side 0: it takes the player alone
ask(const file[],const func[],id,side = 0)
{
	if(!runs(file) || callfunc_begin(func,file) != 1)
		return 0

	callfunc_push_int(id)
	if(side)
		callfunc_push_int(side)

	return callfunc_end()
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- ranks.ini

// the map's own file, or the one for every map:  republic "Enforcer I" 10  and  insurgency "Rebel I" 10, the lowest rank of a ladder first; a line that needs 0 begins a ladder,
// and a fourth word there is the ladder's name
ranks_read()
{
	new dir[128],map[64],path[200]
	get_configsdir(dir,127)
	get_mapname(map,63)
	strtolower(map)
	formatex(path,199,"%s/arp/maps/%s/ranks.ini",dir,map)
	if(!file_exists(path))
		formatex(path,199,"%s/arp/ranks.ini",dir)

	new file = fopen(path,"rt")
	if(!file)
		return

	new line[160],word[16],job[33],need[16],ladder[33]
	while(!feof(file) && g_Ranks < RK_MAX)
	{
		line[0] = 0
		fgets(file,line,159)
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '/')
			continue

		word[0] = 0
		job[0] = 0
		need[0] = 0
		ladder[0] = 0
		new side = parse(line,word,15,job,32,need,15,ladder,32) < 3 ? 0 : equali(word,"republic") ? 1 : equali(word,"insurgency") ? 2 : 0
		if(side && equali(need,"officer") && g_OffNum < RK_OFFMAX)
		{
			g_OffSide[g_OffNum] = side
			copy(g_OffName[g_OffNum++],32,job)
			continue
		}
		if(!is_str_num(need))
			side = 0
		if(!side)
		{
			log_amx("[ARP] ranks.ini: this line is left out: %s",line)
			continue
		}

		g_Rank[g_Ranks][RK_SIDE] = side
		g_Rank[g_Ranks][RK_NEED] = clamp(str_to_num(need),0,RK_MOST)
		copy(g_Rank[g_Ranks][RK_JOB],32,job)
		copy(g_Rank[g_Ranks][RK_LADDER],32,ladder[0] == ';' ? "" : ladder)
		g_Ranks++
	}
	fclose(file)
}

// the number of a job by its whole name, 0 for none on this map
job_by_name(const name[])
{
	new results[64],have[33],want[33]
	copy(want,32,name)
	new num = ARP_FindJobId(want,results,64)
	for(new i;i < num && i < 64;i++)
	{
		ARP_GetJobName(results[i],have,32)
		if(equali(have,name))
			return results[i]
	}

	return 0
}

// An office of the side that no recruiter gives (a job that is not in ranks.ini: the Lord Minister, the Lord Commander, a Legate, and the
// Insurrection's own): its holder loses no reputation and no rank for innocents, citizens of msscript or Proletarian players
bool:appointed(id,side)
	return rank_of(id,side) < 0

// the line of ranks.ini that is his job, -1 for none
rank_of(id,side)
	return rank_line(ARP_GetUserJobId(id),side)

rank_line(jobid,side)
{
	new job[33]
	ARP_GetJobName(jobid,job,32)
	for(new i;i < g_Ranks;i++)
		if(g_Rank[i][RK_SIDE] == side && equali(g_Rank[i][RK_JOB],job))
			return i

	return -1
}

side_title(side,title[],len)
	copy(title,len,side == 1 ? "the Middle Sea Republic" : "the Insurrection")

// the next rank of his ladder, -1: none, or his rank is none of ranks.ini's
rank_next(id,side)
{
	new now = rank_of(id,side)

	return now >= 0 && now + 1 < g_Ranks && g_Rank[now + 1][RK_SIDE] == side && g_Rank[now + 1][RK_NEED] ? now + 1 : -1
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- a death

// ARP_H9Wanted (callfunc): a player of either side killed one of msscript's citizens on foot (arp_h9_civilians) in a town his faction holds in peace: an innocent
public H9Rank_Innocent(by)
{
	if(!get_pcvar_num(p_On) || !person(by) || !g_Loaded[by])
		return 0

	new side = ARP_H9_SideOf(by)
	// a mining map free for all: only the sides arp_h9_mining_ffa_ranks names mind it
	if(side < 1 || side > RK_SIDES || appointed(by,side) || !h9_mining_ranks_keep(side))
		return 0

	strike(by,side)

	return 1
}

// ARP_H9Wanted (callfunc): a player of either side killed somebody. wanted: his faction had a bounty on the victim. innocent: the victim was a Proletarian his faction did not want, in a
// town it holds in peace (1), or a Proletarian player whom no side wanted, on an adventure map (2, arp_h9_adventure_prole_kills)
public H9Rank_Kill(by,id,wanted,innocent)
{
	if(!get_pcvar_num(p_On) || by == id || !person(by) || !g_Loaded[by] || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0

	new side = ARP_H9_SideOf(by)
	if(side < 1 || side > RK_SIDES)
		return 0

	if(innocent)
	{
		// a Proletarian player: only with arp_h9_ranks_prole_kills 1; an appointed office never pays for an innocent. On a mining map free for all a town's innocent costs only
		// the sides arp_h9_mining_ffa_ranks names; one of an adventure map (2) costs as anywhere
		if(!get_pcvar_num(p_ProleKills) || appointed(by,side) || (innocent == 1 && !h9_mining_ranks_keep(side)))
			return 0

		strike(by,side)

		return 1
	}

	new other = ARP_H9_SideOf(id),gain
	if(wanted)
		gain = get_pcvar_num(p_Wanted)
	else if(other >= 1 && other != side && other != ARP_H9_TEAM_PROLETARIAN && (other <= RK_SIDES || ARP_H9_Relation(side,other) == H9_REL_WAR))
		gain = get_pcvar_num(person(id) ? p_Enemy : p_Bot)

	if(gain < 1 || (person(id) && !victim_counts(by,id)))
		return 0

	rep_add(by,side,gain)

	return 1
}

rep_add(id,side,gain)
{
	new had = g_Rep[id][side],next = rank_next(id,side)
	g_Rep[id][side] = min(had + gain,RK_MOST)
	rank_save(id)

	if(next < 0)
		ARP_ClientPrint(id,"Your reputation: %d (+%d).",g_Rep[id][side],gain)
	else if(g_Rep[id][side] < g_Rank[next][RK_NEED])
		ARP_ClientPrint(id,"Your reputation: %d (+%d). %s needs %d.",g_Rep[id][side],gain,g_Rank[next][RK_JOB],g_Rank[next][RK_NEED])
	else if(had < g_Rank[next][RK_NEED])
		ARP_ClientPrint(id,"Your reputation: %d (+%d). You can be promoted to %s: see a recruiter.",g_Rep[id][side],gain,g_Rank[next][RK_JOB])
	else
		ARP_ClientPrint(id,"Your reputation: %d (+%d). %s waits for you at a recruiter.",g_Rep[id][side],gain,g_Rank[next][RK_JOB])
}

// whether this player's death counts for him: the same one does once in arp_h9_ranks_again minutes. It is noted
bool:victim_counts(by,id)
{
	new authid[36],who = 5381,now = get_systime() / 60,again = get_pcvar_num(p_Again),at
	get_user_authid(id,authid,35)
	for(new i;authid[i];i++)
		who = who * 33 + authid[i]
	who = max(who & 0xFFFFFFF,1)

	for(new i;i < RK_VICTIMS;i++)
		if(g_Victim[by][i] == who && now - g_VictimAt[by][i] < again)
			return false

	// in the place of his last one, else of the oldest
	for(new i;i < RK_VICTIMS;i++)
	{
		if(g_Victim[by][i] == who)
		{
			at = i
			break
		}
		if(g_VictimAt[by][i] < g_VictimAt[by][at])
			at = i
	}
	g_Victim[by][at] = who
	g_VictimAt[by][at] = now

	return true
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- an innocent

strike(id,side,bool:own = false)
{
	new now = get_systime(),every = get_pcvar_num(p_Strikes),days = max(get_pcvar_num(p_Days),1),left
	if(now - g_StrikeAt[id][side] >= days * 86400)
		g_Strikes[id][side] = 0

	g_StrikeAt[id][side] = now
	g_Strikes[id][side]++
	g_Rep[id][side] = max(g_Rep[id][side] - max(get_pcvar_num(p_Civil),0),0)

	new what[64]
	copy(what,63,own ? "one of your own side, who did not forgive you" : "an innocent whom your faction protects")

	if(every < 1)
	{
		ARP_ClientPrint(id,"You killed %s. Your reputation falls to %d.",what,g_Rep[id][side])
		strike_notice(id,"Unlawful kill^nYour reputation falls to %d",g_Rep[id][side])
	}
	else if((left = every - g_Strikes[id][side]) > 0)
	{
		ARP_ClientPrint(id,"You killed %s. Your reputation falls to %d. %d more and you lose your rank.",what,g_Rep[id][side],left)
		strike_notice(id,left == 1 ? "Unlawful kill: reputation %d^nOne more unlawful kill and you are demoted" : "Unlawful kill: reputation %d^nYou have %d unlawful kills left before you are demoted",g_Rep[id][side],left)
	}
	else
	{
		g_Strikes[id][side] = 0
		demote(id,side,own)
	}

	rank_save(id)
	ARP_SaveUser(id)
}

// The unlawful kill, in its own popup on the banner art in the middle of the screen (H9V_NOTICE_BANNER), as well as in the chat
strike_notice(id,const fmt[],any:...)
{
	static text[160]
	vformat(text,charsmax(text),fmt,3)
	h9vgui_notice(id,"rank.strike",H9V_NOTICE_BANNER,text,5.0,1.0,255,170,90,-1.0,0.32)
}

// one rank down: the line before his in ranks.ini. From a rank that is not in the file he falls to the highest of the first ladder, and from the lowest he is dismissed
demote(id,side,bool:own = false)
{
	new now = rank_of(id,side),down = -1,job,name[33],authid[36],title[40]
	if(now >= 0)
		down = g_Rank[now][RK_NEED] && now > 0 && g_Rank[now - 1][RK_SIDE] == side ? now - 1 : -1
	else
		for(new i;i < g_Ranks;i++)
		{
			if(g_Rank[i][RK_SIDE] != side)
				continue
			if(down >= 0 && !g_Rank[i][RK_NEED])
				break
			down = i
		}

	get_user_name(id,name,32)
	get_user_authid(id,authid,35)
	side_title(side,title,39)

	if(down >= 0 && (job = job_by_name(g_Rank[down][RK_JOB])) > 0)
	{
		g_Rep[id][side] = min(g_Rep[id][side],g_Rank[down][RK_NEED])
		ARP_SetUserJobId(id,job)
		ARP_SetUserJobRight(id,0)
		ARP_ClientPrint(id,own ? "You killed your own side's people, who did not forgive you. You are demoted to %s." : "You killed innocents whom your faction protects. You are demoted to %s.",g_Rank[down][RK_JOB])
		ARP_Log("Ranks: ^"%s<%d><%s><>^" is demoted to %s by %s",name,get_user_userid(id),authid,g_Rank[down][RK_JOB],title)
		fine_pay(id,side,title)

		return
	}

	new days = max(get_pcvar_num(p_Days),1)
	if(!dismiss(id,side,days,JOIN_DISMISSED))
		return

	g_Rep[id][side] = 0
	ARP_ClientPrint(id,own ? "You killed your own side's people, who did not forgive you. You are dismissed from %s, and it does not take you back for %d days." : "You killed innocents whom your faction protects. You are dismissed from %s, and it does not take you back for %d days.",title,days)
	ARP_Log("Ranks: ^"%s<%d><%s><>^" is dismissed from %s for %d days",name,get_user_userid(id),authid,title,days)
	fine_pay(id,side,title)
}

// the fine of a demotion: arp_h9_ranks_fine percent of his bank, taken from it and paid into the treasury of a town that his side holds (the one he stands in, else the first). With no
// treasury to take it the money leaves the game.
fine_pay(id,side,const title[])
{
	new pct = clamp(get_pcvar_num(p_Fine),0,100),bank = ARP_GetUserBank(id),fine
	if(pct < 1 || bank < 1)
		return

	fine = bank / 100 * pct + bank % 100 * pct / 100
	if(fine < 1)
		return

	new town[16],paid
	if(fine_town(id,side,town,15) && runs("ARP_PropertyTax.amxx") && callfunc_begin("H9Tax_Credit","ARP_PropertyTax.amxx") == 1)
	{
		callfunc_push_str(town)
		callfunc_push_int(fine)
		paid = callfunc_end()
	}

	ARP_SetUserBank(id,bank - fine)
	ARP_ClientPrint(id,paid > 0 ? "The fine is $%d, %d%% of your bank. It goes to the treasury of %s." : "The fine is $%d, %d%% of your bank.",fine,pct,title)
	ARP_Log("Ranks: a fine of $%d (%d%% of the bank) from %d, %s",fine,pct,get_user_userid(id),paid > 0 ? town : "no treasury")
}

// the town whose treasury takes a side's fine: one the side holds, the one he stands in when it is. False when the side holds none or the game has no towns
bool:fine_town(id,side,town[],len)
{
	if(!runs("ARP_Siege.amxx"))
		return false

	new zone[64],name[64],key[16],count = ARP_H9_TownCount(),first = -1

	if(runs("ARP_Zones.amxx"))
		ARP_GetUserZone(id,zone,63)

	for(new i;i < count;i++)
	{
		ARP_H9_TownKey(i,key,15)
		if(ARP_H9_TownHolder(key) != side)
			continue

		if(first < 0)
		{
			first = i
			copy(town,len,key)
		}

		ARP_H9_TownName(key,name,63)
		if(zone[0] && equali(zone,name))
		{
			copy(town,len,key)

			return true
		}
	}

	return first >= 0
}

// he is no member any more: unemployed, without a job right; a uniform of the side comes off with the change of team (ARP_Uniforms). For days (0: none) the side's recruiters do not take
// him back; a longer time that runs already stays
bool:dismiss(id,side,days,why)
{
	new job = job_by_name("Unemployed"),until = get_systime() + min(days,RK_DAYS) * 86400
	if(job < 1)
		return false

	if(days > 0 && until > g_Until[id][side])
	{
		g_Until[id][side] = until
		g_Why[id][side] = why
	}
	ARP_SetUserJobId(id,job)
	ARP_SetUserJobRight(id,0)

	return true
}

// ARP_H9Central (callfunc): a member whom the side has barred loses his place and his reputation with it. The bar has its own end and its own words to him. 1: done
public H9Rank_Dismiss(id,side)
{
	if(!person(id) || !ARP_PlayerReady(id) || side < 1 || side > RK_SIDES || side_of_access(ARP_GetJobAccess(ARP_GetUserJobId(id))) != side || !dismiss(id,side,0,0))
		return 0

	new name[33],authid[36],title[40]
	g_Rep[id][side] = 0
	rank_save(id)
	ARP_SaveUser(id)
	get_user_name(id,name,32)
	get_user_authid(id,authid,35)
	side_title(side,title,39)
	ARP_Log("Ranks: ^"%s<%d><%s><>^" is dismissed from %s: barred",name,get_user_userid(id),authid,title)

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- a member is removed

// the side a job or a player's own letters put him on, as the core has it: the Republic 1, the Insurrection 2, 0 neither
side_of_access(access)
{
	new letters[JOB_ACCESSES + 1],mask
	get_cvar_string(g_PoliceAccessCvar,letters,JOB_ACCESSES)
	mask = ARP_AccessToInt(letters)
	get_cvar_string(g_MedicalAccessCvar,letters,JOB_ACCESSES)
	mask |= ARP_AccessToInt(letters)
	copy(letters,JOB_ACCESSES,"g")
	if(access & (mask | ARP_AccessToInt(letters)))
		return 1

	get_cvar_string("arp_h9_insurgent_access",letters,JOB_ACCESSES)

	return access & ARP_AccessToInt(letters) ? 2 : 0
}

// how many ranks of its ladder are below a line
rank_rung(line)
{
	new rung
	for(;line > 0 && g_Rank[line][RK_NEED] && g_Rank[line - 1][RK_SIDE] == g_Rank[line][RK_SIDE];line--)
		rung++

	return rung
}

// Whether his rank is above the other's, both members of the side. Two ranks of ranks.ini: by their places in their ladders, so the Ensign and the M-Ensign are equals. A rank that is not in
// the file comes from superiors: by the pay of the two jobs, which rises with the rank. The same pay, or none: no order, and the answer is no
bool:rank_above(id,target,side)
{
	new a = rank_of(id,side),b = rank_of(target,side)
	if(a >= 0 && b >= 0)
		return rank_rung(a) > rank_rung(b)

	return job_above(ARP_GetUserJobId(id),ARP_GetUserJobId(target),side)
}

// the place of a job among the officers of ranks.ini, -1: it is not there
off_place(job,side)
{
	new name[33]
	ARP_GetJobName(job,name,32)
	for(new i;i < g_OffNum;i++)
		if(g_OffSide[i] == side && equali(g_OffName[i],name))
			return i

	return -1
}

// Whether a job is higher than another, when not both are on the ladders: two officers of ranks.ini by their order there (a Lord Commander is above a Lord Minister, who is paid more), else by the pay
bool:job_above(high,low,side)
{
	new a = off_place(high,side),b = off_place(low,side)
	if(a >= 0 && b >= 0)
		return a > b

	return 0 < ARP_GetJobSalary(low) < ARP_GetJobSalary(high)
}

// The side he can remove the other from, 0 for none. Both have their place by their job: who is on a side by letters an administrator gave him has no rank, and would still be on it without
// a job. A disguised player is never one to remove: he passes for a soldier or a citizen, who has no such entry either, whatever he is in truth
remove_side(id,target)
{
	new name[33]
	if(!get_pcvar_num(p_On) || !get_pcvar_num(p_Remove) || id == target || !person(id) || !person(target) || !is_user_alive(id) || !is_user_alive(target))
		return 0

	new side = ARP_H9_SideOf(id)
	if(side < 1 || side > RK_SIDES || ARP_H9_SideOf(target) != side || !g_Loaded[id] || !g_Loaded[target] || !ARP_PlayerReady(id) || !ARP_PlayerReady(target) || h9_cover(target,name,32))
		return 0

	if(side_of_access(ARP_GetJobAccess(ARP_GetUserJobId(id))) != side || side_of_access(ARP_GetJobAccess(ARP_GetUserJobId(target))) != side || side_of_access(ARP_H9_OwnAccess(target)) == side)
		return 0

	return rank_above(id,target,side) ? side : 0
}

// near enough for the use key's menu (arp_h9_ctx_range; 150 where that sets no limit)
bool:remove_near(id,target)
{
	new Float:a[3],Float:b[3],Float:range = cvar_exists("arp_h9_ctx_range") ? get_cvar_float("arp_h9_ctx_range") : 0.0
	get_user_origin_f(id,a)
	get_user_origin_f(target,b)

	return get_distance_f(a,b) <= (range > 0.0 ? range : 150.0)
}

// the menu of the use key on a player (ARP_H9Ctx). An entry has room for 23 letters
public ARP_H9CtxBuild(id,target)
{
	new side = remove_side(id,target),name[33]
	if(!side)
		return

	if(h9_cover(id,name,32))
		ARP_H9CtxAdd(side == 1 ? "Remove from MSR" : "Remove from Insurgency","CtxRemove",false,"You are disguised")
	else
		ARP_H9CtxAdd(side == 1 ? "Remove from MSR" : "Remove from Insurgency","CtxRemove")
}

// the one question before it is done
public CtxRemove(id,target)
{
	new side = remove_side(id,target)
	if(!side)
		return

	new text[256],name[33],job[33],title[40],wait[64],days = remove_days()
	get_user_name(target,name,32)
	ARP_GetJobName(ARP_GetUserJobId(target),job,32)
	side_title(side,title,39)
	if(days)
		formatex(wait,63,"^nIts recruiters refuse him for %d day%s.",days,days == 1 ? "" : "s")
	formatex(text,255,"Remove a member^n^nRemove %s (%s)^nfrom %s?%s^n^n1. Remove^n2. Cancel",name,job,title,wait)

	g_AskTarget[id] = target
	g_AskUser[id] = get_user_userid(target)
	g_AskSide[id] = side
	g_AskTill[id] = get_gametime() + ASK_TIME
	arpvgui_show_menu(id,MENU_KEY_1|MENU_KEY_2,text,floatround(ASK_TIME),g_AskMenu,"arprank.remove","Remove a member")
}

remove_days()
	return clamp(get_pcvar_num(p_Removed),0,RK_DAYS)

// everything is looked at again: time has passed since the question
public RemoveAnswer(id,key)
{
	new target = g_AskTarget[id],side = g_AskSide[id],cover[33]
	g_AskTarget[id] = 0
	if(key || !target)
		return PLUGIN_HANDLED

	if(get_gametime() > g_AskTill[id] || !is_user_connected(target) || get_user_userid(target) != g_AskUser[id] || remove_side(id,target) != side || h9_cover(id,cover,32)
	|| !remove_near(id,target) || ask("ARP_JailMod.amxx","H9_Cuffed",id))
	{
		ARP_ClientPrint(id,"You cannot do that now.")

		return PLUGIN_HANDLED
	}

	remove_do(id,target,side)

	return PLUGIN_HANDLED
}

// he is out of the side, and its recruiters do not take him back for arp_h9_ranks_removed days
remove_do(id,target,side)
{
	new name[33],authid[36],job[33],hisname[33],hisauthid[36],hisjob[33],title[40],wait[24]
	get_user_name(id,name,32)
	get_user_authid(id,authid,35)
	ARP_GetJobName(ARP_GetUserJobId(id),job,32)
	get_user_name(target,hisname,32)
	get_user_authid(target,hisauthid,35)
	ARP_GetJobName(ARP_GetUserJobId(target),hisjob,32)
	side_title(side,title,39)

	if(!dismiss(target,side,remove_days(),JOIN_REMOVED))
	{
		ARP_ClientPrint(id,"You cannot do that now.")

		return
	}
	rank_save(target)
	ARP_SaveUser(target)

	new secs = refused(target,side)
	if(secs)
	{
		time_text(secs,wait,23)
		ARP_ClientPrint(id,"You removed %s from %s. Its recruiters may take him back in %s.",hisname,title,wait)
		ARP_ClientPrint(target,"%s removed you from %s. Its recruiters may take you back in %s.",name,title,wait)
	}
	else
	{
		ARP_ClientPrint(id,"You removed %s from %s.",hisname,title)
		ARP_ClientPrint(target,"%s removed you from %s.",name,title)
	}
	log_amx("[ARP] ranks: ^"%s<%d><%s><>^" (%s) removed ^"%s<%d><%s><>^" (%s) from %s, not taken back for %d hours",name,get_user_userid(id),authid,job,hisname,get_user_userid(target),hisauthid,hisjob,
		title,(secs + 3599) / 3600)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- the officers

// the best pay of the ranks that this side's recruiters give, looked up once a minute: the faction window asks often
top_pay(side)
{
	static pay[RK_SIDES + 1],till[RK_SIDES + 1]
	new now = get_systime()
	if(now < till[side])
		return pay[side]

	pay[side] = 0
	for(new i,job;i < g_Ranks;i++)
		if(g_Rank[i][RK_SIDE] == side && (job = job_by_name(g_Rank[i][RK_JOB])) > 0)
			pay[side] = max(pay[side],ARP_GetJobSalary(job))
	till[side] = now + 60

	return pay[side]
}

// the side whose officer he is, 0: none. His rank is one that no recruiter gives, and is paid better than all that they do
officer(id)
{
	if(!get_pcvar_num(p_On) || !get_pcvar_num(p_Officers) || !person(id) || !g_Loaded[id] || !ARP_PlayerReady(id))
		return 0

	new side = ARP_H9_SideOf(id),job = ARP_GetUserJobId(id)
	if(side < 1 || side > RK_SIDES || side_of_access(ARP_GetJobAccess(job)) != side || !appointed(id,side))
		return 0

	return off_place(job,side) >= 0 || ARP_GetJobSalary(job) > top_pay(side) ? side : 0
}

// Whether the officer may demote or remove the other: a member of his side by his job, below him, and not in a disguise (as in remove_side)
bool:under(id,target,side)
{
	new name[33]
	if(id == target || !person(target) || !g_Loaded[target] || !ARP_PlayerReady(target) || ARP_H9_SideOf(target) != side || h9_cover(target,name,32))
		return false
	if(side_of_access(ARP_GetJobAccess(ARP_GetUserJobId(target))) != side || side_of_access(ARP_H9_OwnAccess(target)) == side)
		return false

	return rank_above(id,target,side)
}

// Whether a job is a rank that he can be demoted to: on a ladder of ranks.ini the ranks of that ladder below his, for anybody above them every rank of the side that is lower
bool:below(target,side,job)
{
	if(!ARP_ValidJobId(job) || side_of_access(ARP_GetJobAccess(job)) != side)
		return false

	new now = rank_of(target,side),name[33]
	if(now < 0)
		return job_above(ARP_GetUserJobId(target),job,side)

	ARP_GetJobName(job,name,32)
	for(new i = now;i > 0 && g_Rank[i][RK_NEED] && g_Rank[i - 1][RK_SIDE] == side;i--)
		if(equali(g_Rank[i - 1][RK_JOB],name))
			return true

	return false
}

// Whether a job is a rank that the officer can promote him to: above the member's and below the officer's own
bool:rise(id,target,side,job)
{
	if(!ARP_ValidJobId(job) || side_of_access(ARP_GetJobAccess(job)) != side || !job_above(ARP_GetUserJobId(id),job,side))
		return false

	new now = rank_of(target,side),then = rank_line(job,side)
	if(now >= 0 && then >= 0)
		return rank_rung(then) > rank_rung(now)

	return job_above(job,ARP_GetUserJobId(target),side)
}

// an officer's entries of ARP's menu (/menu, arp_menu): his people, and for an officer line of ranks.ini the tax rates and the capital of the towns his side holds (ARP_H9Treasury)
public EventMenu(Name[],Data[],Len)
{
	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS && officer(Data[0]))
	{
		ARP_AddMenuItem(Data[0],"Promote and demote","MenuMembers")

		new side = h9_treasury_officer(Data[0])
		if(side == 1 || side == 2)
			ARP_AddMenuItem(Data[0],"Town taxes and treasury","MenuTreasury")
	}
}

public MenuMembers(id)
	H9Rank_Members(id)

public MenuTreasury(id)
	h9_treasury_rates_menu(id)

// ARP_H9Factions (callfunc): the side whose people he can demote and remove, 0 none
public H9Rank_Officer(id)
	return officer(id)

// ARP_PropertyTax (callfunc, the seizure of a property in a town): the side of which his job is an officer line of ranks.ini (republic "Captain" officer, ...), 1 or 2, when the job's letters
// are that side's too; 0 for every other job, a rank that a recruiter gives among them. Not the switches: ranks.ini is read at every map start whatever they say
public H9Rank_OfficerLine(id)
{
	if(!person(id) || !ARP_PlayerReady(id))
		return 0

	new job = ARP_GetUserJobId(id),side = side_of_access(ARP_GetJobAccess(job))

	return side >= 1 && side <= RK_SIDES && off_place(job,side) >= 0 ? side : 0
}

public SayMembers(id,Mode,Args[])
{
	#pragma unused Mode,Args

	if(!get_pcvar_num(p_On) || !get_pcvar_num(p_Officers))
		return PLUGIN_CONTINUE
	H9Rank_Members(id)

	return PLUGIN_HANDLED
}

// what keeps an officer from it just now
bool:off_free(id)
{
	new name[33]
	if(h9_cover(id,name,32))
		ARP_ClientPrint(id,"You are disguised.")
	else if(ask("ARP_JailMod.amxx","H9_Cuffed",id))
		ARP_ClientPrint(id,"You cannot do that now.")
	else
		return true

	return false
}

// the members below him who are on the server (ARP_H9Factions calls it too)
public H9Rank_Members(id)
{
	new side = officer(id),title[64],line[80],name[33],job[33],info[12],num
	if(!side)
	{
		ARP_ClientPrint(id,"That is for the officers of the Republic and the Insurrection, above the ranks that recruiters give.")

		return 0
	}
	if(!off_free(id))
		return 0

	formatex(title,63,"%s: members below you",side == 1 ? "Republic" : "Insurrection")
	new menu = menu_create(title,"MembersHandle")
	for(new i = 1;i <= MAX_PLAYERS;i++)
	{
		if(!is_user_connected(i) || !under(id,i,side))
			continue
		get_user_name(i,name,32)
		ARP_GetJobName(ARP_GetUserJobId(i),job,32)
		formatex(line,79,"%s: %s",name,job)
		num_to_str(get_user_userid(i),info,11)
		menu_additem(menu,line,info)
		num++
	}
	if(!num)
	{
		menu_destroy(menu)
		ARP_ClientPrint(id,"Nobody below you is on the server.")

		return 0
	}
	arpvgui_menu_display(id,menu,"arprank.members",title,"MembersHandle")

	return 1
}

// the number a menu line stands for, -1: he closed it
picked(menu,item)
{
	new access,info[12],text[4],callback,pick = -1
	if(item >= 0)
	{
		menu_item_getinfo(menu,item,access,info,11,text,3,callback)
		pick = str_to_num(info)
	}
	menu_destroy(menu)

	return pick
}

public MembersHandle(id,menu,item)
{
	new user = picked(menu,item)
	if(user <= 0)
		return PLUGIN_HANDLED

	g_OffTarget[id] = 0
	for(new i = 1;i <= MAX_PLAYERS;i++)
		if(is_user_connected(i) && get_user_userid(i) == user)
			g_OffTarget[id] = i
	g_OffUser[id] = user
	off_menu(id)

	return PLUGIN_HANDLED
}

// the side, when he is still an officer of it and the other still a member below him: looked at again at every step
off_side(id)
{
	new target = g_OffTarget[id],side = officer(id)
	if(side && target && is_user_connected(target) && get_user_userid(target) == g_OffUser[id] && under(id,target,side))
		return off_free(id) ? side : 0
	ARP_ClientPrint(id,"You cannot do that now.")

	return 0
}

off_title(id,title[],len)
{
	new name[33],job[33]
	get_user_name(g_OffTarget[id],name,32)
	ARP_GetJobName(ARP_GetUserJobId(g_OffTarget[id]),job,32)
	formatex(title,len,"%s: %s",name,job)
}

off_menu(id)
{
	new title[80],line[64],days = remove_days()
	if(!off_side(id))
		return
	off_title(id,title,79)
	new menu = menu_create(title,"MemberHandle")
	menu_additem(menu,"Promote","4")
	menu_additem(menu,"Demote","1")
	if(days)
		formatex(line,63,"Remove, barred for %d day%s",days,days == 1 ? "" : "s")
	else
		copy(line,63,"Remove")
	menu_additem(menu,line,"2")
	menu_additem(menu,"Back","3")
	arpvgui_menu_display(id,menu,"arprank.member",title,"MemberHandle")
}

public MemberHandle(id,menu,item)
{
	switch(picked(menu,item))
	{
		case 1: off_ranks(id,false)
		case 4: off_ranks(id,true)
		case 2: off_ask(id,0)
		case 3: H9Rank_Members(id)
	}

	return PLUGIN_HANDLED
}

// the ranks below his, the highest first. up: those between his and the officer's, the next one first
off_ranks(id,bool:up)
{
	new side = off_side(id),title[80],line[64],name[33],info[12],target = g_OffTarget[id],num,list[128]
	if(!side)
		return
	for(new job = 1,most = ARP_GetJobsNum();job <= most && num < sizeof list;job++)
		if(up ? rise(id,target,side,job) : below(target,side,job))
			list[num++] = job
	if(!num)
	{
		ARP_ClientPrint(id,up ? "There is no rank between that one and yours." : "There is no rank below that one. You can only remove this member.")
		off_menu(id)

		return
	}
	for(new i = 1;i < num;i++)
		for(new k = i;k > 0 && (up ? job_above(list[k - 1],list[k],side) : job_above(list[k],list[k - 1],side));k--)
		{
			new t = list[k]
			list[k] = list[k - 1]
			list[k - 1] = t
		}

	g_OffUp[id] = up
	off_title(id,title,79)
	new menu = menu_create(title,"DemoteHandle")
	for(new i;i < num;i++)
	{
		ARP_GetJobName(list[i],name,32)
		formatex(line,63,"%s ($%d/hr)",name,ARP_H9_PerHour(ARP_GetJobSalary(list[i])))
		num_to_str(list[i],info,11)
		menu_additem(menu,line,info)
	}
	arpvgui_menu_display(id,menu,"arprank.demote",title,"DemoteHandle")
}

public DemoteHandle(id,menu,item)
{
	new job = picked(menu,item)
	if(job > 0)
		off_ask(id,job)

	return PLUGIN_HANDLED
}

bool:off_can(id,side,job)
	return g_OffUp[id] ? rise(id,g_OffTarget[id],side,job) : below(g_OffTarget[id],side,job)

// the one question before it is done. job 0: he is removed
off_ask(id,job)
{
	new side = off_side(id),title[96],name[33],rank[33],line[64]
	if(!side || (job && !off_can(id,side,job)))
		return
	g_OffJob[id] = job
	get_user_name(g_OffTarget[id],name,32)
	if(job)
	{
		ARP_GetJobName(job,rank,32)
		formatex(title,95,"%s %s to %s?",g_OffUp[id] ? "Promote" : "Demote",name,rank)
		formatex(line,63,"%s to %s",g_OffUp[id] ? "Promote" : "Demote",rank)
	}
	else
	{
		formatex(title,95,"Remove %s from %s?",name,side == 1 ? "the Republic" : "the Insurrection")
		copy(line,63,"Remove")
	}
	new menu = menu_create(title,"OfficerHandle")
	menu_additem(menu,line,"1")
	menu_additem(menu,"Back","2")
	arpvgui_menu_display(id,menu,"arprank.sure",title,"OfficerHandle")
}

public OfficerHandle(id,menu,item)
{
	new pick = picked(menu,item)
	if(pick == 2)
		off_menu(id)
	if(pick != 1)
		return PLUGIN_HANDLED

	new side = off_side(id),target = g_OffTarget[id],job = g_OffJob[id]
	if(!side)
		return PLUGIN_HANDLED
	if(!job)
		remove_do(id,target,side)
	else if(off_can(id,side,job))
		move_to(id,target,side,job,g_OffUp[id])
	else
		ARP_ClientPrint(id,"You cannot do that now.")

	return PLUGIN_HANDLED
}

// An officer promotes or demotes him. Demoted, his reputation falls to what the rank needs, so that he does not take the old one back at a recruiter, and he pays a demotion's fine, once in a day
move_to(id,target,side,job,bool:up)
{
	new name[33],authid[36],hisname[33],hisauthid[36],was[33],rank[33],title[40],text[96],now = get_systime()
	get_user_name(id,name,32)
	get_user_authid(id,authid,35)
	get_user_name(target,hisname,32)
	get_user_authid(target,hisauthid,35)
	ARP_GetJobName(ARP_GetUserJobId(target),was,32)
	ARP_GetJobName(job,rank,32)
	side_title(side,title,39)

	ARP_SetUserJobId(target,job)
	ARP_SetUserJobRight(target,0)
	new line = rank_of(target,side)
	if(!up && line >= 0)
		g_Rep[target][side] = min(g_Rep[target][side],g_Rank[line][RK_NEED])

	ARP_ClientPrint(id,"You %s %s to %s.",up ? "promoted" : "demoted",hisname,rank)
	ARP_ClientPrint(target,"%s %s you to %s.",name,up ? "promoted" : "demoted",rank)
	formatex(text,95,"You are %s^nYou are %s now",up ? "promoted" : "demoted",rank)
	h9vgui_notice(target,"rank.strike",H9V_NOTICE_BANNER,text,5.0,1.0,up ? 145 : 255,up ? 215 : 170,up ? 140 : 90,-1.0,0.32)
	if(!up && now - g_FinedAt[target] >= 86400)
	{
		g_FinedAt[target] = now
		fine_pay(target,side,title)
	}
	rank_save(target)
	ARP_SaveUser(target)
	ARP_Log("Ranks: ^"%s<%d><%s><>^" %s ^"%s<%d><%s><>^" from %s to %s",name,get_user_userid(id),authid,up ? "promoted" : "demoted",hisname,get_user_userid(target),hisauthid,was,rank)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- the recruiter

// ARP_NPCs (callfunc): whether this side's recruiter has ranks to offer
public H9Rank_Offers(id,side)
{
	#pragma unused id

	for(new i;i < g_Ranks && get_pcvar_num(p_On);i++)
		if(g_Rank[i][RK_SIDE] == side)
			return 1

	return 0
}

// the seconds until the recruiters take him back. A clock that was set back never makes it longer than the longest time there is
refused(id,side)
	return get_pcvar_num(p_On) && person(id) && side >= 1 && side <= RK_SIDES ? clamp(g_Until[id][side] - get_systime(),0,min(max(max(get_pcvar_num(p_Days),1),remove_days()),RK_DAYS) * 86400) : 0

// hours, and from two days on days
time_text(secs,out[],len)
{
	new hours = (secs + 3599) / 3600
	if(hours >= 48)
		formatex(out,len,"%d days",(hours + 23) / 24)
	else
		formatex(out,len,"%d hour%s",hours,hours == 1 ? "" : "s")
}

// what keeps him from joining a side: JOIN_*. The bars are ARP_H9Central's (an older one has none) and do not need arp_h9_ranks
join_why(id,side)
{
	if(side < 1 || side > RK_SIDES || !person(id))
		return JOIN_FREE

	if(ask("ARP_H9Central.amxx","H9Central_FactionBar",id,side) == 1)
		return JOIN_BARRED

	// the days a dismissed or removed member waits do not hold on a server with HAVOC 9's developer key, nor for a central admin
	if(!refused(id,side) || dev_server() || ask("ARP_H9Central.amxx","H9Central_IsAdmin",id) == 1)
		return JOIN_FREE

	return g_Why[id][side] == JOIN_REMOVED ? JOIN_REMOVED : JOIN_DISMISSED
}

// HAVOC 9's developer key is on this server (data/h9_presence_dev.key with a line in it, which h9_presence reports with), read once a map
bool:dev_server()
{
	static known = -1
	if(known < 0)
	{
		new path[128],line[96]
		get_datadir(path,charsmax(path))
		add(path,charsmax(path),"/h9_presence_dev.key")
		known = 0
		new f = fopen(path,"rt")
		if(f)
		{
			fgets(f,line,charsmax(line))
			fclose(f)
			trim(line)
			known = line[0] ? 1 : 0
		}
	}
	return known == 1
}

// Whether the side takes him in: 1, or 0 with the reason for him in why. ARP_NPCs asks it by callfunc (why with callfunc_push_array), the list and the window here
public H9Rank_Join(id,side,why[],len)
{
	new title[40],left[24],what = join_why(id,side)
	why[0] = 0
	if(what == JOIN_FREE)
		return 1

	side_title(side,title,39)
	if(what == JOIN_BARRED)
	{
		formatex(why,len,"You are barred from %s.",title)

		return 0
	}

	time_text(refused(id,side),left,23)
	title[0] = 'T'
	formatex(why,len,what == JOIN_REMOVED ? "%s removed you. It may take you back in %s." : "%s dismissed you for killing innocents. It may take you back in %s.",title,left)

	return 0
}

// ARP_NPCs (callfunc): the ladder of this side, for a player who stands before its recruiter
public H9Rank_Menu(id,side)
{
	if(!person(id) || !H9Rank_Offers(id,side))
		return 0

	if(!g_Loaded[id])
	{
		ARP_ClientPrint(id,"Your file is not here yet. Try again in a moment.")

		return 0
	}

	g_MenuSide[id] = side
	get_user_origin_f(id,g_MenuFrom[id])
	if(win_open(id))
		return 1

	new title[64],line[96],info[4],why[128],now = rank_of(id,side),bool:mine = ARP_H9_SideOf(id) == side
	if(mine || H9Rank_Join(id,side,why,127))
		formatex(title,63,"Ranks - your reputation: %d",g_Rep[id][side])
	else if(join_why(id,side) == JOIN_BARRED)
		copy(title,63,"Ranks - you are barred")
	else
	{
		time_text(refused(id,side),line,95)
		formatex(title,63,"Ranks - not before %s",line)
	}
	if(why[0])
		refusal_notice(id,why)

	new menu = menu_create(title,"RankMenuHandle"),dim = arpvgui_dim()
	for(new i;i < g_Ranks;i++)
	{
		new job,bool:off = i == now || !mine || g_Rep[id][side] < g_Rank[i][RK_NEED]
		if(g_Rank[i][RK_SIDE] != side || (job = job_by_name(g_Rank[i][RK_JOB])) < 1)
			continue

		if(i == now)
			formatex(line,95,"%s: your rank",g_Rank[i][RK_JOB])
		else if(off)
			formatex(line,95,"%s: reputation %d",g_Rank[i][RK_JOB],g_Rank[i][RK_NEED])
		else
			formatex(line,95,"%s ($%d/hr)",g_Rank[i][RK_JOB],ARP_H9_PerHour(ARP_GetJobSalary(job)))
		num_to_str(i,info,3)
		menu_additem(menu,line,info,0,off ? dim : -1)
	}

	arpvgui_menu_display(id,menu,"arprank.list",title,"RankMenuHandle")

	return 1
}

get_user_origin_f(id,Float:at[3])
{
	new whole[3]
	get_user_origin(id,whole)
	IVecFVec(whole,at)
}

public RankMenuHandle(id,menu,item)
{
	new access,info[4],text[4],callback,pick = -1
	if(item >= 0)
	{
		menu_item_getinfo(menu,item,access,info,3,text,3,callback)
		pick = str_to_num(info)
	}
	menu_destroy(menu)
	rank_pick(id,pick)

	return PLUGIN_HANDLED
}

// whether he still stands where the list was opened for him
bool:rank_here(id)
{
	if(!get_pcvar_num(p_On) || !person(id) || !is_user_alive(id) || !g_MenuSide[id])
		return false

	new Float:at[3]
	get_user_origin_f(id,at)

	return get_distance_f(at,g_MenuFrom[id]) <= 150.0
}

// what the list has to say: in chat, and in the window
// A refusal shows in the recruiter's own banner (ARP_NPCs' slot arp.recruit), so what the recruiter and the list say about it is one box that
// the later one replaces, not two (a game without H9's panels gets the hudmessage and the line in his chat; H9's gets it in the console)
refusal_notice(id,const text[])
{
	h9vgui_notice(id,"arp.recruit",H9V_NOTICE_BANNER,text,4.0,0.5,255,190,120,-1.0,0.45)
	client_print(id,h9vgui_supported(id) && h9_look_on(id) ? print_console : print_chat,"[ARP] %s",text)
}

rank_say(id,bool:refused,const text[],any:...)
{
	new line[160]
	vformat(line,159,text,4)
	if(refused)
		refusal_notice(id,line)
	else
		ARP_ClientPrint(id,"%s",line)
	if(!g_WinUp[id])
		return

	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgRank,Float:{0.0,0.0,0.0},id)
	write_byte(4)
	write_byte(refused)
	write_string(line)
	message_end()
}

// he wants the rank of this line of ranks.ini, from the menu or from the window
rank_pick(id,pick)
{
	new side = g_MenuSide[id]
	if(pick < 0 || pick >= g_Ranks || !rank_here(id) || g_Rank[pick][RK_SIDE] != side)
		return

	new now = rank_of(id,side),job = job_by_name(g_Rank[pick][RK_JOB]),name[33],authid[36],why[128]
	if(ARP_H9_SideOf(id) != side)
		rank_say(id,true,"%s",H9Rank_Join(id,side,why,127) ? "The ranks are for members. Join first." : why)
	else if(now == pick)
		rank_say(id,true,"You are %s already.",g_Rank[pick][RK_JOB])
	else if(now < 0)
		rank_say(id,true,"Your rank was given to you by your superiors. Only they can change it.")
	else if(g_Rep[id][side] < g_Rank[pick][RK_NEED])
		rank_say(id,true,"%s needs a reputation of %d. Yours is %d. Kill who your faction wants, and its enemies.",g_Rank[pick][RK_JOB],g_Rank[pick][RK_NEED],g_Rep[id][side])
	else if(job > 0)
	{
		ARP_SetUserJobId(id,job)
		ARP_SaveUser(id)
		get_user_name(id,name,32)
		get_user_authid(id,authid,35)
		rank_say(id,false,"You are %s now.",g_Rank[pick][RK_JOB])
		ARP_Log("Ranks: ^"%s<%d><%s><>^" becomes %s (reputation ^"%d^")",name,get_user_userid(id),authid,g_Rank[pick][RK_JOB],g_Rep[id][side])
	}
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- the window
//
// A game that draws it (its userinfo key _h9rank is 2; reTS\cl_dll\h9_rank_ui.h) gets the ladders in the message H9RankWin and answers with the client command "h9rank". Every other game
// has the menu. Both take a rank with rank_pick. The message, its first byte the op:
//   1 LINES   byte (1: the first of a new list), byte how many, then each: byte its line in ranks.ini, byte its ladder, long the reputation it needs, long its pay an hour, string the job
//   2 LADDER  byte the ladder, string its name
//   3 STATE   byte flags (1 the credit sign, 2 he is a member, 4 the window comes up), long reputation, byte the line that is his rank (255: none is), byte innocents killed, byte how many
//             cost a rank (0: none do), string the side, string his job, string why the side does not take him in (empty: it does, or he is a member)
//   4 NOTE    byte (1: refused), string
//   5 CLOSE
// h9rank take <line>, close

#define WIN_TASK 42700
#define WIN_LINES 4             // in a message: it has 192 bytes, a line at most 43

bool:win_uses(id)
{
	new key[4]
	if(g_MsgRank < 1 || !get_pcvar_num(p_Window) || !person(id))
		return false

	h9_uinfo_get(id,"_h9rank",key,3)

	return str_to_num(key) >= 2
}

// the window comes up with the side of g_MenuSide; false: his game has none
bool:win_open(id)
{
	if(!win_uses(id))
		return false

	win_list(id,g_MenuSide[id])
	g_WinUp[id] = true
	win_state(id,4)
	remove_task(id + WIN_TASK)
	set_task(1.0,"WinTick",id + WIN_TASK,_,_,"b")

	return true
}

win_shut(id,bool:tell)
{
	if(!g_WinUp[id])
		return

	g_WinUp[id] = false
	remove_task(id + WIN_TASK)
	if(!tell || !is_user_connected(id))
		return

	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgRank,Float:{0.0,0.0,0.0},id)
	write_byte(5)
	message_end()
}

// the ranks of a side that this map has
win_list(id,side)
{
	new line[RK_MAX],ladder[RK_MAX],pay[RK_MAX],num,at = -1
	for(new i,job;i < g_Ranks;i++)
	{
		if(g_Rank[i][RK_SIDE] != side)
			continue
		if(at < 0 || !g_Rank[i][RK_NEED] || g_Rank[i - 1][RK_SIDE] != side)
			at++
		if((job = job_by_name(g_Rank[i][RK_JOB])) < 1)
			continue
		line[num] = i
		ladder[num] = at
		pay[num++] = ARP_H9_PerHour(ARP_GetJobSalary(job))
	}

	for(new from;from < num || !from;from += WIN_LINES)
	{
		new to = min(from + WIN_LINES,num)
		engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgRank,Float:{0.0,0.0,0.0},id)
		write_byte(1)
		write_byte(from ? 0 : 1)
		write_byte(to - from)
		for(new i = from;i < to;i++)
		{
			write_byte(line[i])
			write_byte(ladder[i])
			write_long(g_Rank[line[i]][RK_NEED])
			write_long(pay[i])
			write_string(g_Rank[line[i]][RK_JOB])
		}
		message_end()
	}

	at = -1
	for(new i;i < g_Ranks;i++)
	{
		if(g_Rank[i][RK_SIDE] != side)
			continue
		if(at < 0 || !g_Rank[i][RK_NEED] || g_Rank[i - 1][RK_SIDE] != side)
			at++
		if(g_Rank[i][RK_NEED] || !g_Rank[i][RK_LADDER])
			continue

		engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgRank,Float:{0.0,0.0,0.0},id)
		write_byte(2)
		write_byte(at)
		write_string(g_Rank[i][RK_LADDER])
		message_end()
	}
}

// what the window shows of him, when it is something else than before
win_state(id,flags)
{
	new side = g_MenuSide[id],now[WIN],title[40],job[33],why[112],same
	new bool:member = ARP_H9_SideOf(id) == side,own = member ? rank_of(id,side) : -1
	now[W_FLAGS] = flags | (arp_credit_sign(id) ? 1 : 0) | (member ? 2 : 0)
	now[W_REP] = g_Rep[id][side]
	now[W_OWN] = own < 0 ? 255 : own
	now[W_STRIKES] = get_systime() - g_StrikeAt[id][side] >= max(get_pcvar_num(p_Days),1) * 86400 ? 0 : min(g_Strikes[id][side],255)
	now[W_EVERY] = clamp(get_pcvar_num(p_Strikes),0,255)
	now[W_WHY] = member ? JOIN_FREE : join_why(id,side)
	now[W_HOURS] = now[W_WHY] ? (refused(id,side) + 3599) / 3600 : 0
	now[W_JOB] = ARP_GetUserJobId(id)
	while(same < WIN && now[same] == g_WinWas[id][same])
		same++
	if(same == WIN)
		return

	g_WinWas[id] = now
	g_WinWas[id][W_FLAGS] &= ~4
	side_title(side,title,39)
	ARP_GetJobName(now[W_JOB],job,32)
	if(now[W_WHY])
		H9Rank_Join(id,side,why,111)

	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgRank,Float:{0.0,0.0,0.0},id)
	write_byte(3)
	write_byte(now[W_FLAGS])
	write_long(now[W_REP])
	write_byte(now[W_OWN])
	write_byte(now[W_STRIKES])
	write_byte(now[W_EVERY])
	write_string(title)
	write_string(job)
	write_string(why)
	message_end()
}

// once a second while the window is open: he has walked away, or something has changed
public WinTick(task)
{
	new id = task - WIN_TASK
	if(!rank_here(id) || !win_uses(id))
		win_shut(id,true)
	else
		win_state(id,0)
}

public CmdRankWindow(id)
{
	if(!g_WinUp[id])
		return PLUGIN_HANDLED

	new what[8],arg[8],Float:now = get_gametime()
	read_argv(1,what,7)
	read_argv(2,arg,7)
	if(equal(what,"close"))
	{
		win_shut(id,false)

		return PLUGIN_HANDLED
	}

	if(!rank_here(id))
	{
		win_shut(id,true)

		return PLUGIN_HANDLED
	}

	// ten a second at most
	if(!equal(what,"take") || !arg[0] || !is_str_num(arg) || (now - g_WinCmd[id] < 0.1 && now >= g_WinCmd[id]))
		return PLUGIN_HANDLED

	g_WinCmd[id] = now
	rank_pick(id,str_to_num(arg))
	if(g_WinUp[id])
		win_state(id,0)

	return PLUGIN_HANDLED
}

public SayRank(id,Mode,Args[])
{
	#pragma unused Mode,Args

	if(!get_pcvar_num(p_On))
		return PLUGIN_CONTINUE

	new side = ARP_H9_SideOf(id),job[33],title[40]
	if(side < 1 || side > RK_SIDES)
	{
		ARP_ClientPrint(id,"You serve neither the Republic nor the Insurrection. A recruiter takes you in.")

		return PLUGIN_HANDLED
	}

	new next = rank_next(id,side)
	ARP_GetJobName(ARP_GetUserJobId(id),job,32)
	side_title(side,title,39)
	if(next < 0)
		ARP_ClientPrint(id,"%s of %s, reputation %d.",job,title,g_Rep[id][side])
	else
		ARP_ClientPrint(id,"%s of %s, reputation %d. The next rank is %s, for %d, at a recruiter.",job,title,g_Rep[id][side],g_Rank[next][RK_JOB],g_Rank[next][RK_NEED])

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- what is kept

// "<side>:<reputation>:<strikes>:<when the last>:<not before>" for each side that has something, with ":<why>" behind it when he was removed (JOIN_REMOVED), then "k<victim>:<minute>" for each victim that still counts
rank_text(id,out[],len)
{
	new at,now = get_systime(),again = get_pcvar_num(p_Again)
	out[0] = 0
	for(new side = 1;side <= RK_SIDES;side++)
		if(g_Rep[id][side] || g_Strikes[id][side] || g_Until[id][side] > now)
		{
			at += formatex(out[at],len - at,"%s%d:%d:%d:%d:%d",at ? " " : "",side,g_Rep[id][side],g_Strikes[id][side],g_StrikeAt[id][side],g_Until[id][side])
			if(g_Why[id][side] == JOIN_REMOVED && g_Until[id][side] > now)
				at += formatex(out[at],len - at,":%d",JOIN_REMOVED)
		}
	for(new i;i < RK_VICTIMS && at < len - 20;i++)
		if(g_Victim[id][i] && now / 60 - g_VictimAt[id][i] < again)
			at += formatex(out[at],len - at,"%sk%x:%d",at ? " " : "",g_Victim[id][i],g_VictimAt[id][i])
}

rank_take(id,const text[])
{
	new rest[RK_TEXT],carry[RK_TEXT],piece[64],part[6][16],victims
	rank_zero(id)
	copy(rest,RK_TEXT - 1,text)
	while(rest[0])
	{
		strtok(rest,piece,63,carry,RK_TEXT - 1,' ',1)
		copy(rest,RK_TEXT - 1,carry)
		for(new i,from;i < 6;i++)
		{
			from += copyc(part[i],15,piece[from],':')
			if(piece[from])
				from++
		}

		if(part[0][0] == 'k')
		{
			if(victims < RK_VICTIMS)
			{
				g_Victim[id][victims] = strtol(part[0][1],_,16)
				g_VictimAt[id][victims++] = str_to_num(part[1])
			}
			continue
		}

		new side = str_to_num(part[0])
		if(side < 1 || side > RK_SIDES)
			continue
		g_Rep[id][side] = clamp(str_to_num(part[1]),0,RK_MOST)
		g_Strikes[id][side] = max(str_to_num(part[2]),0)
		g_StrikeAt[id][side] = str_to_num(part[3])
		g_Until[id][side] = str_to_num(part[4])
		g_Why[id][side] = str_to_num(part[5])
	}
}

public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(!get_pcvar_num(p_On) || !person(id) || ARP_SqlHandle() == Empty_Handle)
		return PLUGIN_CONTINUE

	// the character key; none for an authid ARP saves no character under
	new authid[36],key[72],query[160],data[3]
	get_user_authid(id,authid,35)
	rank_clear(id)
	ARP_GetUserKey(id,g_CharKey[id],35)
	if(equal(g_CharKey[id],authid) && (containi(authid,"PENDING") != -1 || containi(authid,"LAN") != -1 || equali(authid,"STEAM_0:0") || containi(authid,"UNKNOWN") != -1))
		g_CharKey[id][0] = 0
	if(!g_CharKey[id][0])
		return PLUGIN_CONTINUE

	if(!g_TableMade)
	{
		g_TableMade = true
		ARP_CleverQuery(ARP_SqlHandle(),"DoneHandle","CREATE TABLE IF NOT EXISTS arp_h9_ranks (authid VARCHAR(36) NOT NULL PRIMARY KEY,service VARCHAR(224),updated INT(11))")
	}

	copy(key,71,g_CharKey[id])
	ARP_SqlEscape(key,71)
	formatex(query,159,"SELECT service FROM arp_h9_ranks WHERE authid='%s'",key)
	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = ++g_Seq[id]
	ARP_CleverQuery(ARP_SqlHandle(),"LoadHandle",query,data,3)

	return PLUGIN_CONTINUE
}

public LoadHandle(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(failstate != TQUERY_SUCCESS || errnum)
	{
		log_amx("[ARP] ranks: a character's reputation could not be read (%s).",error)

		return PLUGIN_CONTINUE
	}

	if(!is_user_connected(id) || get_user_userid(id) != data[1] || g_Seq[id] != data[2])
		return PLUGIN_CONTINUE

	new text[RK_TEXT]
	if(SQL_NumResults(query) > 0)
		SQL_ReadResult(query,0,text,RK_TEXT - 1)

	copy(g_Saved[id],RK_TEXT - 1,text)
	rank_take(id,text)
	g_Loaded[id] = true

	return PLUGIN_CONTINUE
}

public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS)
		rank_save(Data[0])

	return PLUGIN_CONTINUE
}

rank_save(id)
{
	if(!g_CharKey[id][0] || !g_Loaded[id] || ARP_SqlHandle() == Empty_Handle)
		return

	new text[RK_TEXT],key[72],query[440]
	rank_text(id,text,RK_TEXT - 1)
	if(equal(text,g_Saved[id]))
		return

	copy(g_Saved[id],RK_TEXT - 1,text)
	copy(key,71,g_CharKey[id])
	ARP_SqlEscape(key,71)
	formatex(query,439,"REPLACE INTO arp_h9_ranks (authid,service,updated) VALUES ('%s','%s',%d)",key,text,get_systime())
	ARP_CleverQuery(ARP_SqlHandle(),"DoneHandle",query)
}

public DoneHandle(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		log_amx("[ARP] ranks: a character's reputation could not be kept (%s).",error)

	return PLUGIN_CONTINUE
}

// ARP_H9Central (callfunc): the same text for the character's central data, and back from it; an answer of the local table still on its way is ignored then
public H9Central_RankGet(id,text[],len)
{
	text[0] = 0
	if(id < 1 || id > MAX_PLAYERS || !get_pcvar_num(p_On))
		return 0

	rank_text(id,text,len)

	return 1
}

public H9Central_RankLoad(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	g_Seq[id]++
	rank_take(id,text)
	g_Loaded[id] = true

	return 1
}

// A player killed a player, on a roleplay or an adventure map: experience for his character, whatever side he is on. Not for one of his own
// faction or a friend of it, nor of his own squad, and once in arp_h9_kill_xp_again minutes for the same one. Bots and soldiers give none.
public EventKillXp()
{
	new by = read_data(1),id = read_data(2),base = get_pcvar_num(p_KillXp)
	if(base < 1 || by == id || !person(by) || !person(id) || !cvar_exists("msscript_skill_got"))
		return

	new side = ARP_H9_SideOf(by),other = ARP_H9_SideOf(id)
	if(side > ARP_H9_TEAM_NONE && other > ARP_H9_TEAM_NONE && side != ARP_H9_TEAM_PROLETARIAN && other != ARP_H9_TEAM_PROLETARIAN
	&& (side == other || ARP_H9_Relation(side,other) == H9_REL_FRIENDS))
		return
	new group = squad_of(by)
	if(group && group == squad_of(id))
		return

	new one[36],two[36],pair[76],at,now = get_systime()
	get_user_authid(by,one,charsmax(one))
	get_user_authid(id,two,charsmax(two))
	formatex(pair,charsmax(pair),"%s %s",one,two)
	if(TrieGetCell(g_KillXp,pair,at) && now - at < get_pcvar_num(p_KillXpAgain) * 60)
		return
	TrieSetCell(g_KillXp,pair,now)

	new weapon[40]
	read_data(3,weapon,charsmax(weapon))
	replace_all(weapon,charsmax(weapon),"^"","")
	replace_all(weapon,charsmax(weapon),";","")
	server_cmd("msscript_kill_xp %d %d %d %d ^"%s^"",by,id,base,max(get_pcvar_num(p_KillXpLevel),0),weapon)
}

// ARP_H9Tags: the number his squad shares here, 0 for none
squad_of(id)
{
	if(is_plugin_loaded("ARP_H9Tags.amxx",true) < 0 || callfunc_begin("H9Tags_GroupOf","ARP_H9Tags.amxx") != 1)
		return 0
	callfunc_push_int(id)
	return callfunc_end()
}

// msscript (pickups.cpp ReportMutantKill): a player killed a monster that is an enemy of players. kind 0 a monster (arp_h9_ranks_mutant),
// 1 a mini-boss or a boss-sized monster, 2 the final boss, for which every player in play is told (arp_h9_ranks_boss). Reputation with his
// own side; a Proletarian, a player of no side and one not loaded yet get none.
public CmdMutantKilled()
{
	new arg[8]
	read_argv(1,arg,7)
	new id = str_to_num(arg)
	read_argv(2,arg,7)
	new kind = str_to_num(arg)
	if(!get_pcvar_num(p_On) || id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || !person(id) || !g_Loaded[id])
		return PLUGIN_HANDLED

	new side = ARP_H9_SideOf(id),gain = get_pcvar_num(kind > 0 ? p_RepBoss : p_RepMutant)
	if(side < 1 || side > RK_SIDES || gain <= 0)
		return PLUGIN_HANDLED
	if(kind <= 0)
	{
		if(++g_Mutants[id] < get_pcvar_num(p_RepMutants))
			return PLUGIN_HANDLED
		g_Mutants[id] = 0
	}
	rep_add(id,side,gain)

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- team kills (arp_h9_forgive)

// a roleplay map by its name, ARP_Core's rule (H9_RoleplayMap): never an adventure map, never a match
bool:roleplay_map()
{
	new map[64]
	get_mapname(map,63)

	return equali(map,"rp_",3) || equali(map,"tsrp_",5) || containi(map,"_rp_") != -1 || containi(map,"_tsrp_") != -1
}

// where a team kill is asked about: a roleplay map, and an adventure map with arp_h9_forgive_adventure 1 (never a match)
bool:forgive_map()
{
	if(roleplay_map())
		return true
	new map[64]
	get_mapname(map,63)
	return get_pcvar_num(p_ForgiveAdv) != 0 && equali(map,"adv_",4)
}

// the sides whose team kills are asked about: the Republic, the Insurrection and the factions of players. The Proletarians are no side that one kills his own of
bool:forgive_side(side)
	return side == ARP_H9_TEAM_MSR || side == ARP_H9_TEAM_INSURRECTION || side > ARP_H9_SIDE_BASE

// ARP_H9Wanted (callfunc) with two or three numbers; 0 when it does not run
wanted_ask(const func[],id,side,stars = -1)
{
	if(!runs("ARP_H9Wanted.amxx") || callfunc_begin(func,"ARP_H9Wanted.amxx") != 1)
		return 0

	callfunc_push_int(id)
	callfunc_push_int(side)
	if(stars >= 0)
		callfunc_push_int(stars)

	return callfunc_end()
}

// A death: one player of a side killed by another of the same side, neither a bot, not by himself or the world. A victim his own side wants (stars over his head) is fair game and not asked
public EventTeamKill()
{
	new by = read_data(1),id = read_data(2)
	if(!get_pcvar_num(p_Forgive) || by == id || !person(by) || !person(id) || !forgive_map())
		return

	// a mining map free for all with arp_h9_mining_ffa_teamkill 0: a team kill is free there too
	new side = ARP_H9_SideOf(by)
	if(!forgive_side(side) || ARP_H9_SideOf(id) != side || h9_mining_free(side,side) || wanted_ask("H9Wanted_StarsFor",id,side) > 0)
		return

	new name[33]
	get_user_name(by,name,32)

	if(g_FgNum[id] >= FG_QUEUE)
	{
		// no room for one more question: it is decided as an unanswered one is
		forgive_decide(id,get_user_userid(by),side,name,get_pcvar_num(p_ForgiveTimeout) != 0,true)

		return
	}

	new n = g_FgNum[id]++
	g_FgUser[id][n] = get_user_userid(by)
	g_FgSide[id][n] = side
	copy(g_FgName[id][n],32,name)

	if(!g_FgUp[id])
		forgive_ask(id)
}

// the question about the first team kill that waits
forgive_ask(id)
{
	if(g_FgNum[id] < 1)
	{
		g_FgUp[id] = false

		return
	}

	new text[256],more[48],secs = clamp(get_pcvar_num(p_ForgiveTime),10,600)
	if(g_FgNum[id] > 1)
		formatex(more,47,"^n(%d more wait after this one)",g_FgNum[id] - 1)
	formatex(text,255,"Team kill^n^n%s killed you.^nDo you forgive them?%s^n^n1. Yes, I forgive them^n2. No",g_FgName[id][0],more)

	g_FgUp[id] = true
	remove_task(id + FG_TASK)
	set_task(float(secs),"ForgiveTimeout",id + FG_TASK)
	arpvgui_show_menu(id,MENU_KEY_1|MENU_KEY_2,text,secs,g_FgMenu,"arprank.forgive","Team kill")
}

// the first team kill is decided, and the next one is asked about
forgive_pop(id,bool:punish,bool:answered)
{
	if(g_FgNum[id] < 1)
		return

	new user = g_FgUser[id][0],side = g_FgSide[id][0],name[33]
	copy(name,32,g_FgName[id][0])

	for(new i = 1;i < g_FgNum[id];i++)
	{
		g_FgUser[id][i - 1] = g_FgUser[id][i]
		g_FgSide[id][i - 1] = g_FgSide[id][i]
		copy(g_FgName[id][i - 1],32,g_FgName[id][i])
	}
	g_FgNum[id]--
	g_FgUp[id] = false
	remove_task(id + FG_TASK)

	forgive_decide(id,user,side,name,punish,answered)
}

public ForgiveAnswer(id,key)
{
	if(id < 1 || id > MAX_PLAYERS || !g_FgUp[id] || g_FgNum[id] < 1)
		return PLUGIN_HANDLED

	forgive_pop(id,key != 0,true)
	forgive_ask(id)

	return PLUGIN_HANDLED
}

public ForgiveTimeout(task)
{
	new id = task - FG_TASK
	if(id < 1 || id > MAX_PLAYERS || !g_FgUp[id])
		return

	forgive_pop(id,get_pcvar_num(p_ForgiveTimeout) != 0,false)
	forgive_ask(id)
}

// the victim leaves: every team kill that waits for him is decided as an unanswered one is
forgive_leave(id)
{
	new punish = get_pcvar_num(p_ForgiveTimeout) != 0
	while(g_FgNum[id] > 0)
		forgive_pop(id,bool:punish,false)
}

// What a team kill comes to. Forgiven: nothing, and both are told. Not: the side wants the killer with arp_h9_forgive_stars stars (ARP_H9Wanted), and for the Republic and the Insurrection
// it is an unlawful kill (strike), as an innocent is; a faction of players has no reputation, so only the stars. A killer who has left the server gets nothing.
forgive_decide(id,user,side,const name[],bool:punish,bool:answered)
{
	new by,last = min(get_maxplayers(),MAX_PLAYERS),victim[33],authid[36]
	for(new i = 1;i <= last;i++)
		if(is_user_connected(i) && get_user_userid(i) == user)
			by = i

	new bool:here = is_user_connected(id) != 0
	if(here)
		get_user_name(id,victim,32)
	else
		copy(victim,32,"Your victim")

	if(!by || !person(by))
	{
		if(here && answered)
			ARP_ClientPrint(id,"%s has left the server: nothing happens to them.",name)

		return
	}

	if(!punish)
	{
		ARP_ClientPrint(by,answered ? "%s has forgiven you for killing them." : "%s did not answer in time: you are forgiven for killing them.",victim)
		if(here && answered)
			ARP_ClientPrint(id,"You forgave %s.",name)

		return
	}

	new stars = wanted_ask("H9Wanted_SideStars",by,side,clamp(get_pcvar_num(p_ForgiveStars),1,5))
	ARP_ClientPrint(by,answered ? "%s did not forgive you for killing them." : "%s did not answer in time, and you are not forgiven for killing them.",victim)
	if(here && answered)
		ARP_ClientPrint(id,"You did not forgive %s.",name)

	if(get_pcvar_num(p_On) && g_Loaded[by] && side >= 1 && side <= RK_SIDES && ARP_H9_SideOf(by) == side && !appointed(by,side))
		strike(by,side,true)

	get_user_authid(by,authid,35)
	ARP_Log("Ranks: ^"%s<%d><%s><>^" was not forgiven a team kill by %s%s (stars %d)",name,user,authid,victim,answered ? "" : ", who did not answer",stars)
}
