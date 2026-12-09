#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <sqlx>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Pay>
#define ARPVGUI_PAGED
#include <ApolloRP_VGui>

// H9: ARP_H9Ranks -- the reputation of a character with the Republic and with the Insurrection, and the ranks it opens at their recruiters (arp_h9_ranks; docs\ARP_FACTIONS.txt).
//
// A member of either side gains reputation with it by killing who it wants, and the members and soldiers of the factions it is at war with. ranks.ini says which jobs a recruiter offers
// and the reputation each needs. A superior or an administrator promotes as before; those ranks need no reputation.
//
// Who guards a town loses reputation when he kills somebody innocent there: a Proletarian, player or bot, whom his faction does not want, in a town it holds and that is not in siege
// (ARP_H9Wanted decides that, H9Rank_Kill). Every arp_h9_ranks_strikes of them cost him a rank, the lowest rank his place: he is dismissed, and this side's recruiters do not take him back
// for arp_h9_ranks_days days. The count begins again when he has killed no innocent for that many days.
//
// It is kept with the character: in the table arp_h9_ranks of the server, or with its central data (H9Central_RankGet, H9Central_RankLoad).

#define RK_MAX     64           // lines of ranks.ini
#define RK_SIDES   2            // the Republic 1, the Insurrection 2: ARP_H9_SideOf's numbers
#define RK_VICTIMS 8            // the players whose death last counted, for arp_h9_ranks_again
#define RK_TEXT    224
#define RK_MOST    1000000

enum _:RANK
{
	RK_SIDE,
	RK_NEED,
	RK_JOB[33],
	RK_LADDER[33]           // on a line that begins a ladder: its name, or nothing
}

new g_Rank[RK_MAX][RANK],g_Ranks

new p_On
new p_Wanted
new p_Enemy
new p_Bot
new p_Again
new p_Civil
new p_Strikes
new p_Days
new p_Window

new g_Rep[MAX_PLAYERS + 1][RK_SIDES + 1]
new g_Strikes[MAX_PLAYERS + 1][RK_SIDES + 1]
new g_StrikeAt[MAX_PLAYERS + 1][RK_SIDES + 1]           // when he last killed an innocent (get_systime)
new g_Until[MAX_PLAYERS + 1][RK_SIDES + 1]              // the recruiters do not take him back before this
new g_Victim[MAX_PLAYERS + 1][RK_VICTIMS]
new g_VictimAt[MAX_PLAYERS + 1][RK_VICTIMS]             // in minutes of get_systime

new g_CharKey[MAX_PLAYERS + 1][36]
new bool:g_Loaded[MAX_PLAYERS + 1]
new g_Saved[MAX_PLAYERS + 1][RK_TEXT]
new g_Seq[MAX_PLAYERS + 1]
new bool:g_TableMade

new g_MenuSide[MAX_PLAYERS + 1]
new Float:g_MenuFrom[MAX_PLAYERS + 1][3]                // where he stood when the list was opened: it is a recruiter's

enum _:WIN
{
	W_FLAGS,
	W_REP,
	W_OWN,
	W_STRIKES,
	W_EVERY,
	W_HOURS,
	W_JOB
}

new g_MsgRank                                           // H9RankWin
new bool:g_WinUp[MAX_PLAYERS + 1]
new g_WinWas[MAX_PLAYERS + 1][WIN]                      // what his window shows
new Float:g_WinCmd[MAX_PLAYERS + 1]

public plugin_init()
{
	ARP_RegisterPlugin("H9 Ranks","1.0","H9","Reputation with the Republic and the Insurrection, and the ranks it opens")

	p_On = register_cvar("arp_h9_ranks","0")
	// the reputation for killing a player the faction wants, a player of a faction it is at war with, and a soldier of one
	p_Wanted = register_cvar("arp_h9_ranks_wanted","5")
	p_Enemy = register_cvar("arp_h9_ranks_enemy","5")
	p_Bot = register_cvar("arp_h9_ranks_soldier","1")
	// the minutes in which the same player counts once
	p_Again = register_cvar("arp_h9_ranks_again","1440")
	// innocents in a town of one's own: the reputation each costs, how many cost a rank (0: none do), the days a dismissed member is not taken back
	p_Civil = register_cvar("arp_h9_ranks_innocent","5")
	p_Strikes = register_cvar("arp_h9_ranks_strikes","3")
	p_Days = register_cvar("arp_h9_ranks_days","3")
	// 1: the ranks open as a window in a game that draws it. 0: the menu
	p_Window = register_cvar("arp_h9_ranks_window","0")
	g_MsgRank = engfunc(EngFunc_RegUserMsg,"H9RankWin",-1)
	register_clcmd("h9rank","CmdRankWindow")

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	ARP_RegisterChat("/rank","SayRank","- says your reputation with your faction and what the next rank needs")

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
	win_shut(id,false)
	rank_clear(id)
}

rank_clear(id)
{
	win_shut(id,true)
	g_Seq[id]++
	g_Loaded[id] = false
	g_CharKey[id][0] = 0
	g_Saved[id][0] = 0
	g_MenuSide[id] = 0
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
	}
	arrayset(g_Victim[id],0,RK_VICTIMS)
	arrayset(g_VictimAt[id],0,RK_VICTIMS)
}

bool:person(id)
	return id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id)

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
		new side = parse(line,word,15,job,32,need,15,ladder,32) < 3 || !is_str_num(need) ? 0 : equali(word,"republic") ? 1 : equali(word,"insurgency") ? 2 : 0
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

// the line of ranks.ini that is his job, -1 for none
rank_of(id,side)
{
	new job[33]
	ARP_GetJobName(ARP_GetUserJobId(id),job,32)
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

// ARP_H9Wanted (callfunc): a player of either side killed somebody. wanted: his faction had a bounty on the victim. innocent: the victim was a Proletarian his faction did not want, in a
// town it holds in peace
public H9Rank_Kill(by,id,wanted,innocent)
{
	if(!get_pcvar_num(p_On) || by == id || !person(by) || !g_Loaded[by] || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0

	new side = ARP_H9_SideOf(by)
	if(side < 1 || side > RK_SIDES)
		return 0

	if(innocent)
	{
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

strike(id,side)
{
	new now = get_systime(),every = get_pcvar_num(p_Strikes),days = max(get_pcvar_num(p_Days),1),left
	if(now - g_StrikeAt[id][side] >= days * 86400)
		g_Strikes[id][side] = 0

	g_StrikeAt[id][side] = now
	g_Strikes[id][side]++
	g_Rep[id][side] = max(g_Rep[id][side] - max(get_pcvar_num(p_Civil),0),0)

	if(every < 1)
		ARP_ClientPrint(id,"You killed an innocent whom your faction protects. Your reputation falls to %d.",g_Rep[id][side])
	else if((left = every - g_Strikes[id][side]) > 0)
		ARP_ClientPrint(id,"You killed an innocent whom your faction protects. Your reputation falls to %d. %d more and you lose your rank.",g_Rep[id][side],left)
	else
	{
		g_Strikes[id][side] = 0
		demote(id,side)
	}

	rank_save(id)
	ARP_SaveUser(id)
}

// one rank down: the line before his in ranks.ini. From a rank that is not in the file he falls to the highest of the first ladder, and from the lowest he is dismissed
demote(id,side)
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
		ARP_ClientPrint(id,"You killed innocents whom your faction protects. You are demoted to %s.",g_Rank[down][RK_JOB])
		ARP_Log("Ranks: ^"%s<%d><%s><>^" is demoted to %s by %s",name,get_user_userid(id),authid,g_Rank[down][RK_JOB],title)

		return
	}

	if((job = job_by_name("Unemployed")) < 1)
		return

	new days = max(get_pcvar_num(p_Days),1)
	g_Rep[id][side] = 0
	g_Until[id][side] = get_systime() + days * 86400
	ARP_SetUserJobId(id,job)
	ARP_SetUserJobRight(id,0)
	ARP_ClientPrint(id,"You killed innocents whom your faction protects. You are dismissed from %s, and it does not take you back for %d days.",title,days)
	ARP_Log("Ranks: ^"%s<%d><%s><>^" is dismissed from %s for %d days",name,get_user_userid(id),authid,title,days)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------- the recruiter

// ARP_NPCs (callfunc): whether this side's recruiter has ranks to offer, and the seconds until he takes a dismissed member back
public H9Rank_Offers(id,side)
{
	#pragma unused id

	for(new i;i < g_Ranks && get_pcvar_num(p_On);i++)
		if(g_Rank[i][RK_SIDE] == side)
			return 1

	return 0
}

public H9Rank_Refused(id,side)
	return get_pcvar_num(p_On) && person(id) && side >= 1 && side <= RK_SIDES ? clamp(g_Until[id][side] - get_systime(),0,max(get_pcvar_num(p_Days),1) * 86400) : 0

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

	new title[64],line[96],info[4],now = rank_of(id,side),bool:mine = ARP_H9_SideOf(id) == side
	formatex(title,63,"Ranks - your reputation: %d",g_Rep[id][side])

	new menu = menu_create(title,"RankMenuHandle")
	for(new i;i < g_Ranks;i++)
	{
		new job
		if(g_Rank[i][RK_SIDE] != side || (job = job_by_name(g_Rank[i][RK_JOB])) < 1)
			continue

		if(i == now)
			formatex(line,95,"\d%s: your rank",g_Rank[i][RK_JOB])
		else if(!mine || g_Rep[id][side] < g_Rank[i][RK_NEED])
			formatex(line,95,"\d%s: reputation %d",g_Rank[i][RK_JOB],g_Rank[i][RK_NEED])
		else
			formatex(line,95,"%s ($%d/hr)",g_Rank[i][RK_JOB],ARP_H9_PerHour(ARP_GetJobSalary(job)))
		num_to_str(i,info,3)
		menu_additem(menu,line,info)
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
rank_say(id,bool:refused,const text[],any:...)
{
	new line[160]
	vformat(line,159,text,4)
	ARP_ClientPrint(id,"%s",line)
	if(!g_WinUp[id])
		return

	message_begin(MSG_ONE,g_MsgRank,_,id)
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

	new now = rank_of(id,side),job = job_by_name(g_Rank[pick][RK_JOB]),name[33],authid[36]
	if(ARP_H9_SideOf(id) != side)
		rank_say(id,true,"The ranks are for members. Join first.")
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
// A game that draws it (its userinfo key _h9rank is 1; reTS\cl_dll\h9_rank_ui.h) gets the ladders in the message H9RankWin and answers with the client command "h9rank". Every other game
// has the menu. Both take a rank with rank_pick. The message, its first byte the op:
//   1 LINES   byte (1: the first of a new list), byte how many, then each: byte its line in ranks.ini, byte its ladder, long the reputation it needs, long its pay an hour, string the job
//   2 LADDER  byte the ladder, string its name
//   3 STATE   byte flags (1 the credit sign, 2 he is a member, 4 the window comes up), long reputation, byte the line that is his rank (255: none is), byte innocents killed, byte how many
//             cost a rank (0: none do), short hours until a dismissed member is taken back, string the side, string his job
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

	get_user_info(id,"_h9rank",key,3)

	return str_to_num(key) > 0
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

	message_begin(MSG_ONE,g_MsgRank,_,id)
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
		message_begin(MSG_ONE,g_MsgRank,_,id)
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

		message_begin(MSG_ONE,g_MsgRank,_,id)
		write_byte(2)
		write_byte(at)
		write_string(g_Rank[i][RK_LADDER])
		message_end()
	}
}

// what the window shows of him, when it is something else than before
win_state(id,flags)
{
	new side = g_MenuSide[id],now[WIN],title[40],job[33],same
	new bool:member = ARP_H9_SideOf(id) == side,own = member ? rank_of(id,side) : -1
	now[W_FLAGS] = flags | (arp_credit_sign(id) ? 1 : 0) | (member ? 2 : 0)
	now[W_REP] = g_Rep[id][side]
	now[W_OWN] = own < 0 ? 255 : own
	now[W_STRIKES] = get_systime() - g_StrikeAt[id][side] >= max(get_pcvar_num(p_Days),1) * 86400 ? 0 : min(g_Strikes[id][side],255)
	now[W_EVERY] = clamp(get_pcvar_num(p_Strikes),0,255)
	now[W_HOURS] = min((H9Rank_Refused(id,side) + 3599) / 3600,32767)
	now[W_JOB] = ARP_GetUserJobId(id)
	while(same < WIN && now[same] == g_WinWas[id][same])
		same++
	if(same == WIN)
		return

	g_WinWas[id] = now
	g_WinWas[id][W_FLAGS] &= ~4
	side_title(side,title,39)
	ARP_GetJobName(now[W_JOB],job,32)

	message_begin(MSG_ONE,g_MsgRank,_,id)
	write_byte(3)
	write_byte(now[W_FLAGS])
	write_long(now[W_REP])
	write_byte(now[W_OWN])
	write_byte(now[W_STRIKES])
	write_byte(now[W_EVERY])
	write_short(now[W_HOURS])
	write_string(title)
	write_string(job)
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

// "<side>:<reputation>:<strikes>:<when the last>:<not before>" for each side that has something, then "k<victim>:<minute>" for each victim that still counts
rank_text(id,out[],len)
{
	new at,now = get_systime(),again = get_pcvar_num(p_Again)
	out[0] = 0
	for(new side = 1;side <= RK_SIDES;side++)
		if(g_Rep[id][side] || g_Strikes[id][side] || g_Until[id][side] > now)
			at += formatex(out[at],len - at,"%s%d:%d:%d:%d:%d",at ? " " : "",side,g_Rep[id][side],g_Strikes[id][side],g_StrikeAt[id][side],g_Until[id][side])
	for(new i;i < RK_VICTIMS && at < len - 20;i++)
		if(g_Victim[id][i] && now / 60 - g_VictimAt[id][i] < again)
			at += formatex(out[at],len - at,"%sk%x:%d",at ? " " : "",g_Victim[id][i],g_VictimAt[id][i])
}

rank_take(id,const text[])
{
	new rest[RK_TEXT],carry[RK_TEXT],piece[64],part[5][16],victims
	rank_zero(id)
	copy(rest,RK_TEXT - 1,text)
	while(rest[0])
	{
		strtok(rest,piece,63,carry,RK_TEXT - 1,' ',1)
		copy(rest,RK_TEXT - 1,carry)
		for(new i,from;i < 5;i++)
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
