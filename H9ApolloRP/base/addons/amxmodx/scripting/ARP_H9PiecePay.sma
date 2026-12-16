#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Pay>

// ARP_H9PiecePay -- H9: pay by work, for the jobs at the bottom (docs\ARP_FACTORY_PAY.txt).
//
// The jobs of arp_h9_piecepay_jobs (as shipped Unemployed and Laborer) get no salary by the minute. Each payday they are paid instead for what they did since
// the last: the things they found in the trash, the seconds they crafted, the benches they repaired. Another plugin says what was done with ARP_H9AddEarned
// (include\ApolloRP_H9Piece.inc); configs\arp\piecepay.ini says what each kind of work pays. A player who has not touched his keys for arp_h9_piecepay_afk seconds
// is paid nothing, and a payday pays at most arp_h9_piecepay_cap. The core keeps what was earned and pays it into the bank at the payday, or when he leaves.
//
// THE CAP (below, at "the cap kept") is the character's, for a payday's time on every server together. With the paydays on the real clock (arp_h9_payday above 0
// and arp_h9_payday_clock 1, the same moment on every server) what he earned by work since the last payday is counted with the character, so that leaving, a
// map change, another character or another server does not give him the cap again: the table arp_h9_piecepay (authid, period, earned) under the key ARP keeps
// his rows under, and a central character's data, the key "piecepay" ("<period> <dollars>"), which ARP_H9Central reads and writes with H9Central_PieceLoad
// and H9Central_PieceGet. Under central the cap's value comes from havoc9.org (the setting piecepayCap), which ARP_H9Central puts into arp_h9_piecepay_cap.
// Without the clock the cap counts what the core holds for the next payday, as before.
//
// THE FORWARD ARP_Salary: this plugin answers PLUGIN_HANDLED for a player of such a job, so the core adds no minute of salary. It has to be listed before
// ARP_PayScale in plugins.ini (which would pay the minute itself) and after ARP_HungerMod and ARP_JailMod; it registers no item, so its place moves no item.
//
// AN ADVENTURE MAP (arp_h9_adventure_on 1): ARP_Core keeps this plugin running there for the mining (ARP_H9Mining's work "mine", the asteroid's crystals) and
// for nothing else: no other work is paid there. No salary is paid there either; the core pays what was earned at the payday, or when he leaves.

#define WORKS 16                    // lines of piecepay.ini
#define WHY_LEN 24                  // a kind of work's name, with its end
#define UNITS_MAX 100000            // the most units one call counts
#define LOOK 2.0                    // seconds between two looks at who is at his keys
#define TOLD_EVERY 60.0             // seconds between two "you are away" notes
#define CAP_BACKOFF 60.0            // seconds nothing is tried again after the database failed

#define CAP_SQL_TABLE_SQLITE "CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),period INT(11),earned INT(11),UNIQUE (authid))"
#define CAP_SQL_TABLE_MYSQL  "CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),period INT(11),earned INT(11),UNIQUE KEY (authid))"
#define CAP_SQL_READ         "SELECT period,earned FROM %s WHERE authid='%s'"
#define CAP_SQL_PUT_SQLITE   "INSERT OR REPLACE INTO %s (authid,period,earned) VALUES ('%s',%d,%d)"
#define CAP_SQL_PUT_MYSQL    "REPLACE INTO %s (authid,period,earned) VALUES ('%s',%d,%d)"

new p_On                            // arp_h9_piecepay
new p_Jobs                          // arp_h9_piecepay_jobs
new p_Afk                           // arp_h9_piecepay_afk
new p_Cap                           // arp_h9_piecepay_cap
new p_Adventure                     // arp_h9_adventure_on (ARP_Core): only the mining is paid
new p_Clock                         // arp_h9_payday_clock (ARP_Core): the paydays on the real clock, and the cap counted with the character

new g_WName[WORKS][WHY_LEN]         // the kinds of work of piecepay.ini
new g_WPay[WORKS]                   // dollars ...
new g_WPer[WORKS]                   // ... for so many units
new g_Works
new g_Unknown[WORKS][WHY_LEN]       // kinds of work that were asked for and have no line, said once in the log
new g_Unknowns

new bool:g_NoCore                   // the core has no ARP_H9_AddEarned: nothing is paid by work, and the salary stays

new Float:g_Active[MAX_PLAYERS + 1] // when he last touched his keys
new Float:g_Ang[MAX_PLAYERS + 1][3]
new Float:g_Told[MAX_PLAYERS + 1]
new g_Btn[MAX_PLAYERS + 1]
new g_Rest[MAX_PLAYERS + 1][WORKS]  // what a kind of work earned below a dollar, kept for the next time
new g_Paid[MAX_PLAYERS + 1]         // dollars by work since he came, for arp_h9_piecepay_list

// the cap kept: dollars by work of the character in a payday's period, on every server together
new g_CapPeriod[MAX_PLAYERS + 1]    // the period g_CapDone counts in (period_now()); -1: none
new g_CapDone[MAX_PLAYERS + 1]
new bool:g_CapDirty[MAX_PLAYERS + 1] // counted since his row was last written
new g_CapKey[MAX_PLAYERS + 1][36]
new g_CapKnown[MAX_PLAYERS + 1]     // 0: his row has not been read; 1: asked for; 2: read (or he has none), or the central character's data gave it
new g_CapSeq[MAX_PLAYERS + 1]
new bool:g_CapCentral[MAX_PLAYERS + 1] // his central character's data holds it, and the table is not written for him
new g_CapTable[64]
new g_CapMade
new Float:g_CapFailUntil

public plugin_natives()
{
	register_library("arp_h9piece")
	register_native("ARP_H9AddEarned","_AddEarned")
	set_native_filter("NativeFilter")
}

// a core without the natives still loads this plugin: then nothing is paid by work
public NativeFilter(const name[],index,trap)
{
	if(!equal(name,"ARP_H9_AddEarned") && !equal(name,"ARP_H9_Earned"))
		return PLUGIN_CONTINUE
	if(!trap)
		g_NoCore = true

	return PLUGIN_HANDLED
}

public plugin_init()
{
	// 1: the jobs of arp_h9_piecepay_jobs are paid for their work at the payday, not by the minute. 0: every job has its salary, as in stock ARP
	p_On = register_cvar("arp_h9_piecepay","0")
	// the jobs paid by work, their names as the jobs have them, ; between two
	p_Jobs = register_cvar("arp_h9_piecepay_jobs","Unemployed;Laborer")
	// seconds without a key or a turn of the view after which a player's work is not paid; 0: always paid
	p_Afk = register_cvar("arp_h9_piecepay_afk","120")
	// the most a character earns by work in a payday's time, on every server together (with arp_h9_payday_clock 1); 0: no limit. Under central havoc9.org sets it
	p_Cap = register_cvar("arp_h9_piecepay_cap","2500")

	register_concmd("arp_h9_piecepay_list","CmdList",_,"- who is paid by work, what he has earned for the next payday, and the kinds of work of piecepay.ini")
	register_srvcmd("arp_h9_piecepay_reload","CmdReload",_,"- reads configs\arp\piecepay.ini again")
}

public ARP_Init()
{
	p_Adventure = get_cvar_pointer("arp_h9_adventure_on")
	p_Clock = get_cvar_pointer("arp_h9_payday_clock")
	ARP_RegisterPlugin("PiecePay",ARP_VERSION,"H9","Pays the jobs at the bottom for their work at the payday, not by the minute")
	ARP_RegisterEvent("Player_Ready","EventPlayerReady")
	ARP_RegisterEvent("Player_Save","EventPlayerSave")
	works_read()
	set_task(LOOK,"Look",_,_,_,"b")
}

public ARP_Error(const reason[])
	pause("d")

public client_putinserver(id)
{
	g_Active[id] = get_gametime()
	g_Told[id] = 0.0
	g_Btn[id] = 0
	g_Paid[id] = 0
	for(new w;w < WORKS;w++)
		g_Rest[id][w] = 0
	cap_forget(id)
	g_CapKey[id][0] = 0
	g_CapCentral[id] = false
}

// ---------------------------------------------------------------------------------------------------------------------- piecepay.ini

works_read()
{
	g_Works = 0
	g_Unknowns = 0
	new file = ARP_FileOpen("piecepay.ini","r")
	if(!file)
	{
		log_amx("[ARP] PiecePay: there is no configs\arp\piecepay.ini: no work is paid")
		return
	}

	new line[128],name[WHY_LEN],pay[12],per[12],no
	while(!feof(file))
	{
		fgets(file,line,charsmax(line))
		no++
		trim(line)
		if(!line[0] || line[0] == ';')
			continue

		name[0] = 0
		pay[0] = 0
		per[0] = 0
		new n = parse(line,name,charsmax(name),pay,charsmax(pay),per,charsmax(per))
		if(n < 2 || !is_str_num(pay) || (n > 2 && !is_str_num(per)) || str_to_num(pay) > 100000 || (n > 2 && (str_to_num(per) < 1 || str_to_num(per) > 100000)))
		{
			log_amx("[ARP] PiecePay: piecepay.ini line %d is not <work> <dollars> [units]: it does nothing",no)
			continue
		}
		if(g_Works >= WORKS)
		{
			log_amx("[ARP] PiecePay: piecepay.ini has more than %d kinds of work: line %d does nothing",WORKS,no)
			continue
		}
		copy(g_WName[g_Works],WHY_LEN - 1,name)
		g_WPay[g_Works] = str_to_num(pay)
		g_WPer[g_Works] = n > 2 ? str_to_num(per) : 1
		g_Works++
	}
	fclose(file)
}

work_of(const why[])
{
	for(new w;w < g_Works;w++)
		if(equali(g_WName[w],why))
			return w

	// said once in the log, so that a plugin's new kind of work is noticed
	for(new u;u < g_Unknowns;u++)
		if(equali(g_Unknown[u],why))
			return -1
	if(g_Unknowns < WORKS)
		copy(g_Unknown[g_Unknowns++],WHY_LEN - 1,why)
	log_amx("[ARP] PiecePay: piecepay.ini has no line for the work ^"%s^": it is not paid",why)

	return -1
}

// ---------------------------------------------------------------------------------------------------------------------- who is paid

bool:on()
	return get_pcvar_num(p_On) && !g_NoCore

// his job is one of arp_h9_piecepay_jobs
bool:piece_job(id)
{
	if(!ARP_PlayerReady(id))
		return false
	new job = ARP_GetUserJobId(id)
	if(!ARP_ValidJobId(job))
		return false

	new name[33],list[192],one[33]
	ARP_GetJobName(job,name,charsmax(name))
	get_pcvar_string(p_Jobs,list,charsmax(list))
	while(list[0])
	{
		strtok(list,one,charsmax(one),list,charsmax(list),';')
		trim(one)
		if(one[0] && equali(one,name))
			return true
	}

	return false
}

// for ARP_HUD (callfunc): 1 when he is paid by work, and the HUD shows what he has earned in the place of a salary
public H9Piece_Job(id)
	return id >= 1 && id <= MAX_PLAYERS && on() && is_user_connected(id) && piece_job(id) ? 1 : 0

// a click in the inventory window or a bench's (h9inv) and a pick in a menu are his hands on the keys too: the view does not turn while a window is open
public client_command(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
	{
		new cmd[12]
		read_argv(0,cmd,charsmax(cmd))
		if(equali(cmd,"h9inv") || equali(cmd,"menuselect"))
			g_Active[id] = get_gametime()
	}

	return PLUGIN_CONTINUE
}

// whether he has touched his keys or turned his view lately
public Look()
{
	new players[MAX_PLAYERS],num,Float:now = get_gametime(),Float:ang[3]
	get_players(players,num,"ch")
	for(new i;i < num;i++)
	{
		new id = players[i],btn = pev(id,pev_button)
		pev(id,pev_v_angle,ang)
		if(btn != g_Btn[id] || floatabs(ang[0] - g_Ang[id][0]) > 0.5 || floatabs(ang[1] - g_Ang[id][1]) > 0.5)
			g_Active[id] = now
		g_Btn[id] = btn
		g_Ang[id] = ang

		// a row that could not be read is asked for again (after CAP_BACKOFF)
		if(!g_CapKnown[id] && g_CapKey[id][0] && !g_CapCentral[id])
			cap_ask(id)
	}
}

bool:away(id)
{
	new afk = get_pcvar_num(p_Afk)

	return afk > 0 && get_gametime() - g_Active[id] > float(afk)
}

// ---------------------------------------------------------------------------------------------------------------------- the pay

// the core asks once a minute whether to pay the minute's salary: not to a job paid by work
public ARP_Salary(id)
{
	if(!on() || !piece_job(id))
		return PLUGIN_CONTINUE

	// what he earned is paid, and said in one line with its pay tax, by ARP_Core right after this (H9_PayLine); here only that he did no work
	if(ARP_H9_PaydayNow() && ARP_H9_Earned(id) <= 0 && ARP_H9_PayMinutes())
		ARP_ClientPrint(id,"Payday: your job pays for work done (the trash, crafting, repairs, mining), and you did none.")

	return PLUGIN_HANDLED
}

// ARP_H9AddEarned(id,amount,const why[]): so many units of a kind of work were done; answers the dollars added to his pay
public _AddEarned(plugin,params)
{
	if(params < 3)
		return 0
	new id = get_param(1),units = get_param(2),why[WHY_LEN]
	get_string(3,why,charsmax(why))
	if(id < 1 || id > MAX_PLAYERS || units < 1 || !on() || !is_user_connected(id) || is_user_bot(id) || !piece_job(id))
		return 0
	// on an adventure map the mining alone is paid
	if(p_Adventure && get_pcvar_num(p_Adventure) && !equali(why,"mine"))
		return 0

	new Float:now = get_gametime()
	if(away(id))
	{
		if(now - g_Told[id] >= TOLD_EVERY)
		{
			g_Told[id] = now
			ARP_ClientPrint(id,"You were away from your keys: that work is not paid.")
		}
		return 0
	}

	new w = work_of(why)
	if(w < 0 || !g_WPay[w])
		return 0

	// dollars for so many units, and what is below a dollar kept for the next time
	new sum = min(units,UNITS_MAX) * g_WPay[w] + g_Rest[id][w],dollars = sum / g_WPer[w]
	g_Rest[id][w] = sum % g_WPer[w]

	// the cap: with the paydays on the real clock what the character earned by work in this payday's time, wherever he earned it; else what the core holds
	new cap = get_pcvar_num(p_Cap),period = period_now()
	if(cap > 0 && ARP_H9_PayMinutes())
	{
		new room = cap - (period >= 0 ? cap_done(id,period) : ARP_H9_Earned(id))
		if(room <= 0)
		{
			if(now - g_Told[id] >= TOLD_EVERY)
			{
				g_Told[id] = now
				ARP_ClientPrint(id,"You have earned the most a payday pays for work ($%d)%s. More work is paid after the payday.",cap,period >= 0 ? ", on every server together" : "")
			}
			return 0
		}
		dollars = min(dollars,room)
	}
	if(dollars < 1)
		return 0

	new added = ARP_H9_AddEarned(id,dollars)
	g_Paid[id] += added
	if(period >= 0 && added > 0)
	{
		cap_done(id,period)
		g_CapDone[id] = g_CapDone[id] > 0x7FFFFFFF - added ? 0x7FFFFFFF : g_CapDone[id] + added
		g_CapDirty[id] = true
	}

	return added
}

// ---------------------------------------------------------------------------------------------------------------------- the cap kept

// The payday's period: the number of the payday on the real clock (UTC minutes / arp_h9_payday), the same on every server; -1 when the paydays are not on
// the clock (arp_h9_payday 0 or arp_h9_payday_clock 0), and the cap then counts what the core holds for the next payday
period_now()
{
	new minutes = ARP_H9_PayMinutes()
	if(minutes < 1 || !p_Clock || !get_pcvar_num(p_Clock))
		return -1

	return get_systime() / 60 / minutes
}

// dollars by work in the period; a new period starts at none
cap_done(id,period)
{
	if(g_CapPeriod[id] != period)
	{
		g_CapPeriod[id] = period
		g_CapDone[id] = 0
	}

	return g_CapDone[id]
}

// nothing counted, and his row not read
cap_forget(id)
{
	g_CapPeriod[id] = -1
	g_CapDone[id] = 0
	g_CapDirty[id] = false
	g_CapKnown[id] = 0
	g_CapSeq[id]++
}

// "<period> <dollars>", as the central character's data and the row hold it
cap_parse(id,const text[])
{
	new p[16],d[16]
	parse(text,p,charsmax(p),d,charsmax(d))
	g_CapPeriod[id] = p[0] && is_str_num(p) ? str_to_num(p) : -1
	g_CapDone[id] = g_CapPeriod[id] >= 0 && is_str_num(d) ? str_to_num(d) : 0
}

// the key of his character, the one ARP keeps his rows under; none for a bot and an authid ARP keeps no character under (as ARP_H9Mining's add_key)
cap_key(id,key[],len)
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

cap_db_fail(const what[],const why[])
{
	if(get_gametime() >= g_CapFailUntil)
		log_amx("[ARP] PiecePay: the database failed (%s: %s): what was earned by work this payday is not read or stored for now",what,why)
	g_CapFailUntil = get_gametime() + CAP_BACKOFF
}

// the table, made once: arp_h9_piecepay, and for a map whose users table is not arp_users that table's name after it
bool:cap_db_table()
{
	if(g_CapMade)
		return true

	new users[64]
	ARP_GetTable(USERS,users,charsmax(users))
	copy(g_CapTable,charsmax(g_CapTable),"arp_h9_piecepay")
	if(!equali(users,"arp_users"))
	{
		new n = strlen(g_CapTable)
		g_CapTable[n++] = '_'
		for(new i;users[i] && n < charsmax(g_CapTable);i++)
		{
			new c = users[i]
			if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')
				g_CapTable[n++] = c
		}
		g_CapTable[n] = 0
	}

	new err,msg[128],Handle:db = SQL_Connect(ARP_SqlHandle(),err,msg,charsmax(msg))
	if(db == Empty_Handle || err)
	{
		cap_db_fail("connect",msg)
		return false
	}
	new query[300]
	formatex(query,charsmax(query),ARP_SqlMode() == MYSQL ? CAP_SQL_TABLE_MYSQL : CAP_SQL_TABLE_SQLITE,g_CapTable)
	new Handle:st = SQL_PrepareQuery(db,"%s",query),bool:ok = SQL_Execute(st) ? true : false
	if(!ok)
		SQL_QueryError(st,msg,charsmax(msg))
	SQL_FreeHandle(st)
	SQL_FreeHandle(db)
	if(!ok)
	{
		cap_db_fail("create",msg)
		return false
	}
	g_CapMade = 1
	return true
}

// only while pay by work is on and the paydays are on the clock
bool:cap_db_ready()
{
	if(!on() || period_now() < 0 || get_gametime() < g_CapFailUntil || ARP_SqlHandle() == Empty_Handle)
		return false
	return cap_db_table()
}

// his row is asked for; the answer is CapDbRead
cap_ask(id)
{
	if(!g_CapKey[id][0] || g_CapCentral[id] || g_CapKnown[id] || !cap_db_ready())
		return

	new key[72],query[200],data[3]
	copy(key,charsmax(key),g_CapKey[id])
	ARP_SqlEscape(key,charsmax(key))
	formatex(query,charsmax(query),CAP_SQL_READ,g_CapTable,key)
	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = g_CapSeq[id]
	g_CapKnown[id] = 1
	ARP_CleverQuery(ARP_SqlHandle(),"CapDbRead",query,data,3)
}

// what the row holds for this period is added to what he earned while it was asked for
public CapDbRead(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || get_user_userid(id) != data[1] || g_CapSeq[id] != data[2] || g_CapKnown[id] != 1)
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		g_CapKnown[id] = 0
		cap_db_fail("read",error)
		return PLUGIN_CONTINUE
	}
	new period = period_now()
	if(SQL_NumResults(query) > 0 && period >= 0 && SQL_ReadResult(query,0) == period)
	{
		new done = max(SQL_ReadResult(query,1),0)
		cap_done(id,period)
		g_CapDone[id] = g_CapDone[id] > 0x7FFFFFFF - done ? 0x7FFFFFFF : g_CapDone[id] + done
	}
	g_CapKnown[id] = 2
	return PLUGIN_CONTINUE
}

cap_save(id)
{
	if(id < 1 || id > MAX_PLAYERS || g_CapKnown[id] != 2 || g_CapCentral[id] || !g_CapDirty[id] || !g_CapKey[id][0] || !cap_db_ready())
		return

	new key[72],query[220]
	copy(key,charsmax(key),g_CapKey[id])
	ARP_SqlEscape(key,charsmax(key))
	formatex(query,charsmax(query),ARP_SqlMode() == MYSQL ? CAP_SQL_PUT_MYSQL : CAP_SQL_PUT_SQLITE,g_CapTable,key,g_CapPeriod[id],g_CapDone[id])
	g_CapDirty[id] = false
	ARP_CleverQuery(ARP_SqlHandle(),"CapDbDone",query)
}

public CapDbDone(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		cap_db_fail("write",error)
	return PLUGIN_CONTINUE
}

// His character has loaded (ARP_Core's Player_Ready): its row is read. Another character of his (ARP_H9Chars) counts from none and has its own row read; the
// one before was written when ARP saved it (H9_CharOut).
public EventPlayerReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || g_CapCentral[id])
		return PLUGIN_CONTINUE

	new key[36]
	cap_key(id,key,charsmax(key))
	// the same character again: what is counted stays (a row that could not be read is asked for again by Look)
	if(equal(key,g_CapKey[id]))
		return PLUGIN_CONTINUE

	cap_forget(id)
	copy(g_CapKey[id],charsmax(g_CapKey[]),key)
	cap_ask(id)
	return PLUGIN_CONTINUE
}

// ARP_Core saves the character (every arp_save_interval seconds, when he leaves, at a map change, when the character is let go): his row is written with it
public EventPlayerSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	cap_save(Data[0])
	return PLUGIN_CONTINUE
}

// ARP_H9Central (callfunc): a central character is in play, and its data's "piecepay" is this ("<period> <dollars>", "" for none)
public H9Central_PieceLoad(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	cap_forget(id)
	g_CapCentral[id] = true
	g_CapKnown[id] = 2
	cap_parse(id,text)
	return 0
}

// ... and what to save: 1 and the text, 0 for none (the key is taken out), -1 when this server does not count it (the key is left as it is)
public H9Central_PieceGet(id,text[],len)
{
	text[0] = 0
	new period = period_now()
	if(id < 1 || id > MAX_PLAYERS || !on() || period < 0 || !g_CapCentral[id])
		return -1
	if(cap_done(id,period) <= 0)
		return 0

	formatex(text,len,"%d %d",period,g_CapDone[id])
	return 1
}

// ... the central character is no longer in play: the player goes on with his local one, whose row is read
public H9Central_PieceDrop(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	cap_forget(id)
	g_CapCentral[id] = false
	g_CapKey[id][0] = 0
	if(is_user_connected(id) && ARP_PlayerReady(id))
	{
		cap_key(id,g_CapKey[id],charsmax(g_CapKey[]))
		cap_ask(id)
	}
	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- consoles

public CmdList(id,level,cid)
{
	if(!ARP_CmdAccess(id,cid,1))
		return PLUGIN_HANDLED

	new jobs[192]
	get_pcvar_string(p_Jobs,jobs,charsmax(jobs))
	new period = period_now()
	console_print(id,"[ARP] Pay by work is %s, for %s; away after %d s; a payday pays at most %d%s.",on() ? "on" : g_NoCore ? "off (the core has no ARP_H9_AddEarned)" : "off",jobs,get_pcvar_num(p_Afk),get_pcvar_num(p_Cap),
		period >= 0 ? " a character, on every server together" : " (what the core holds: the paydays are not on the clock)")
	for(new w;w < g_Works;w++)
		console_print(id,"  %s: $%d for %d",g_WName[w],g_WPay[w],g_WPer[w])

	new players[MAX_PLAYERS],num,name[33]
	get_players(players,num,"ch")
	for(new i;i < num;i++)
	{
		new p = players[i]
		if(!piece_job(p))
			continue
		get_user_name(p,name,charsmax(name))
		console_print(id,"  #%d %s: $%d for the next payday, $%d by work since he came, $%d of the cap this payday (%s)%s",get_user_userid(p),name,ARP_H9_Earned(p),g_Paid[p],
			period >= 0 ? cap_done(p,period) : ARP_H9_Earned(p),g_CapCentral[p] ? "central" : g_CapKnown[p] == 2 ? "read" : g_CapKnown[p] == 1 ? "asked" : "not read",away(p) ? ", AWAY" : "")
	}

	return PLUGIN_HANDLED
}

public CmdReload()
{
	works_read()
	server_print("[ARP] PiecePay: %d kinds of work read from piecepay.ini.",g_Works)

	return PLUGIN_HANDLED
}
