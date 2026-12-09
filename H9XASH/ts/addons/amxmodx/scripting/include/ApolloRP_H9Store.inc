/*
 * ApolloRP_H9Store.inc -- H9: a plugin's own tables, written in one step with the players' items and money. It knows no ships and no homes: those are the plugin's.
 *
 *   st_open()                 at map start, waiting for the answer: ARP's SQLite database and the names of its tables. The caller makes its own tables with st_now.
 *   st_begin() ... st_commit()   ONE change, whole or not at all. Between them:
 *       st_add(...)           the plugin's own rows, as SQL that ends with ";"
 *       st_touch(num)         this number (a ship, a home) is part of the change
 *       st_item(id,item,num), st_money(id,bank,wallet)   what a player WILL have when the change is done
 *       st_credit(key,amount) money for the bank account of somebody who is not here
 *   st_retry()                once a second or so: writes a player again whose change failed
 *
 * WHAT THE PLUGIN HAS TO DO
 *   #define ST_WHO "ships"   before the include: the word in its log lines
 *   st_mark(num)              a function of the plugin: a change with this number (st_touch) failed. The plugin writes the thing whole, later, until that works.
 *   st_loaded(id)             on ARP's event Player_Ready
 *   st_saving(id)             on ARP's event Player_Save
 *   st_gone(id)               in client_putinserver
 *   st_order()                in plugin_init: the plugin stands before ARP_Inventory in plugins.ini, and the log says so when it does not
 *
 * PLAYERS ARE PART OF THE CHANGE. Apollo RP writes a player's items and money every few minutes. A container that is written at once beside a player who is
 * not would double what he put in when the server dies in between. So every commit also writes, in the same step, what changed on every player since he was
 * last written: the change is complete or it did not happen, for everybody who took part in how the items got there.
 *
 * THE ORDER. The SQLite module has one worker that runs queries in the order they were handed over, the core's as well. The core hands over a DELETE as soon
 * as a count becomes 0. So a change is committed BEFORE the players' items and money are set in memory: st_item and st_money say what they will be.
 *
 * A COMMIT THAT FAILS (a full disk) changes nothing in the database. Its numbers and all players are marked, and they are written whole until it works. Only a
 * server that dies before that is done can lose or double what the failed change moved.
 *
 * THE CENTRAL DATABASE. With g_StCentral the books are HAVOC 9's, and ARP_H9Central writes them (docs\ARP_CENTRAL.txt): the SQL of a change is left out, and st_commit tells the
 * plugin which of its numbers (st_mark) and which players (st_central) the change is about. They are sent together a moment later, each as it is in memory then. Such a plugin has
 * #define ST_CENTRAL before the include.
 *
 * TWO PLUGINS WITH THIS INCLUDE each have their own marks of what changed. A commit writes the counts as they are when it is handed over, and the worker keeps that
 * order, so the last one written is always the newest; a kind that one of them has written is written once more by the other, with the number it has then. Money has
 * no hook and is compared with what was last written, by whichever plugin: each commit tells the others what it wrote (H9St_Wrote), and a failed one that everybody is
 * to be written again (H9St_Failed). One thing is forbidden: no st_commit inside ARP_InvOnCount or ARP_H9_ItemCount. Another plugin is in the middle of setting what
 * it has committed then, and half of it would be written over the whole.
 */

#if defined _ApolloRP_H9Store_included
	#endinput
#endif

#define _ApolloRP_H9Store_included

#include <amxmodx>
#include <sqlx>
#include <ApolloRP>

#if !defined ST_WHO
	#define ST_WHO "store"
#endif

#define ST_TEXT 16000        // one change, as text: the natives take 16383 characters
#define ST_WORDS 64          // 32 kinds of item to a word
#define ST_PLANS 24          // the players' items one change names
#define ST_TOUCH 8           // the numbers one change names

new bool:g_StCentral                         // the books are the central database
new Handle:g_Sql = Empty_Handle
new g_TUsers[64]
new g_TItems[64]

new g_St[ST_TEXT]
new g_StLen
new bool:g_StBad
new g_StOut                                  // changes handed over and not answered
new g_StTouch[ST_TOUCH]
new g_StTouches

new g_PlanNum
new g_PlanId[ST_PLANS]
new g_PlanItem[ST_PLANS]
new g_PlanCount[ST_PLANS]
new bool:g_PlanMoney[MAX_PLAYERS + 1]
new g_PlanBank[MAX_PLAYERS + 1]
new g_PlanWallet[MAX_PLAYERS + 1]

new bool:g_StKnown[MAX_PLAYERS + 1]          // ARP has loaded him: what he has may be written
new g_StKey[MAX_PLAYERS + 1][36]
new bool:g_StAll[MAX_PLAYERS + 1]            // write everything he has
new g_StDirty[MAX_PLAYERS + 1][ST_WORDS]     // the kinds whose count changed since he was written
new g_StBank[MAX_PLAYERS + 1]                // his money as it was last written
new g_StWallet[MAX_PLAYERS + 1]
new bool:g_StLate                            // the count hook does not reach this plugin (st_order)

new bool:g_StWrote[MAX_PLAYERS + 1]          // the change that is being made writes him
new g_StFwdWrote
new g_StFwdFailed

new g_StErr[256]

stock st_quote(out[],len,const text[])
	SQL_QuoteString(Empty_Handle,out,len,text)

// A query that waits for its answer: at map start only. The caller frees the query.
stock Handle:st_now(Handle:conn,const query[])
{
	new Handle:q = SQL_PrepareQuery(conn,"%s",query)
	if(q == Empty_Handle)
		return Empty_Handle

	if(!SQL_Execute(q))
	{
		SQL_QueryError(q,g_StErr,charsmax(g_StErr))
		SQL_FreeHandle(q)
		return Empty_Handle
	}

	return q
}

// The database. False: g_StErr says why.
stock bool:st_open(&Handle:conn)
{
	conn = Empty_Handle

	if(ARP_SqlMode() != SQLITE)
	{
		copy(g_StErr,charsmax(g_StErr),"they need ARP's SQLite database (arp_sql_type)")
		return false
	}

	g_Sql = ARP_SqlHandle()
	if(g_Sql == Empty_Handle)
	{
		copy(g_StErr,charsmax(g_StErr),"ARP has no database")
		return false
	}

	ARP_GetTable(USERS,g_TUsers,charsmax(g_TUsers))
	ARP_GetTable(ITEMS,g_TItems,charsmax(g_TItems))
	g_StFwdWrote = CreateMultiForward("H9St_Wrote",ET_IGNORE,FP_CELL,FP_CELL,FP_CELL)
	g_StFwdFailed = CreateMultiForward("H9St_Failed",ET_IGNORE)

	new code
	conn = SQL_Connect(g_Sql,code,g_StErr,charsmax(g_StErr))

	return conn != Empty_Handle
}

// The count hook reaches a plugin only before ARP_Inventory, whose answer ends it
stock st_order()
{
	new file[64],inv = is_plugin_loaded("ARP_Inventory.amxx",true),me = get_plugin(-1,file,charsmax(file))
	if(inv == -1 || inv > me)
		return

	g_StLate = true
	log_amx("[ARP] %s: %s belongs before ARP_Inventory.amxx in plugins.ini: until then every change writes every player whole",ST_WHO,file)
}

// ---------------------------------------------------------------------------------------------------------------------- one change

stock st_begin()
{
	if(g_StLen)
		log_amx("[ARP] %s: a change was begun inside another: %s",ST_WHO,g_St)

	g_StLen = copy(g_St,charsmax(g_St),"BEGIN IMMEDIATE;")
	g_StBad = false
	g_StTouches = 0
	g_PlanNum = 0
	arrayset(g_PlanMoney,false,sizeof(g_PlanMoney))
	arrayset(g_StWrote,false,sizeof(g_StWrote))
}

stock st_add(const fmt[],any:...)
{
	static text[2048]
	if(g_StCentral)
		return

	new len = vformat(text,charsmax(text),fmt,2)

	// room for the COMMIT stays free
	if(len >= charsmax(text) || g_StLen + len > charsmax(g_St) - 16)
	{
		g_StBad = true
		return
	}

	g_StLen += copy(g_St[g_StLen],charsmax(g_St) - g_StLen,text)
}

stock st_touch(num)
{
	for(new i;i < g_StTouches;i++)
		if(g_StTouch[i] == num)
			return

	if(g_StTouches < ST_TOUCH)
		g_StTouch[g_StTouches++] = num
}

stock st_item(id,item,num)
{
	if(g_PlanNum >= ST_PLANS)
	{
		g_StBad = true
		return
	}

	g_PlanId[g_PlanNum] = id
	g_PlanItem[g_PlanNum] = item
	g_PlanCount[g_PlanNum++] = num
}

stock st_money(id,bank,wallet)
{
	g_PlanMoney[id] = true
	g_PlanBank[id] = bank
	g_PlanWallet[id] = wallet
}

stock st_credit(const key[],amount)
{
	new who[84]
	st_quote(who,charsmax(who),key)
	st_add("UPDATE %s SET bankmoney=bankmoney+%d WHERE authid='%s';",g_TUsers,amount,who)
}

// The change is handed over: from here on it is done whole, or not at all. False: it was too long and was not handed over.
stock bool:st_commit()
{
#if defined ST_CENTRAL
	if(g_StCentral)
	{
		g_StLen = 0
		for(new i;i < g_StTouches;i++)
			st_mark(g_StTouch[i])
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(st_here(id) && st_planned(id))
				st_central(id)
		st_central(0)

		return true
	}
#endif

	// the players the change names, then the others while there is room
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(st_here(id) && st_planned(id))
			st_player(id)

	if(!g_StBad)
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(st_here(id) && !st_planned(id) && (g_StAll[id] || g_StLate || st_changed(id)))
				st_player_fit(id)

	if(g_StBad)
	{
		log_amx("[ARP] %s: a change of %d characters is too long and was not written: %.200s",ST_WHO,g_StLen,g_St)
		g_StLen = 0
		st_failed(g_StTouch,g_StTouches)
		return false
	}

	g_StLen += copy(g_St[g_StLen],charsmax(g_St) - g_StLen,"COMMIT;")

	new data[ST_TOUCH + 1]
	data[0] = g_StTouches
	for(new i;i < g_StTouches;i++)
		data[i + 1] = g_StTouch[i]

	g_StOut++
	SQL_ThreadQuery(g_Sql,"StDone",g_St,data,ST_TOUCH + 1)
	g_StLen = 0

	new none
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_StWrote[id])
			ExecuteForward(g_StFwdWrote,none,id,g_StBank[id],g_StWallet[id])

	return true
}

public StDone(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,size,queuetime

	g_StOut--

	if(failstate == TQUERY_SUCCESS && !errnum)
		return

	log_amx("[ARP] %s: a change was not written (%s): it is written again",ST_WHO,error)

	new nums[ST_TOUCH]
	for(new i;i < data[0] && i < ST_TOUCH;i++)
		nums[i] = data[i + 1]
	st_failed(nums,data[0])
}

// Another plugin's commit, or this one's, has written a player's money
public H9St_Wrote(id,bank,wallet)
{
	// what another plugin has written into this server's database says nothing about the central one
	if(g_StCentral)
		return

	g_StBank[id] = bank
	g_StWallet[id] = wallet
}

public H9St_Failed()
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		g_StAll[id] = true
}

// Memory is ahead of the database: the plugin writes these numbers whole, st_retry everybody's belongings
stock st_failed(const nums[],count)
{
	for(new i;i < count && i < ST_TOUCH;i++)
		st_mark(nums[i])

	new none
	ExecuteForward(g_StFwdFailed,none)
}

// ---------------------------------------------------------------------------------------------------------------------- the players in a change

// A player who has left stays known until his slot is taken again: ARP's natives stop the plugin when they are asked about him, and the core has written him
stock bool:st_here(id)
	return g_StKnown[id] && is_user_connected(id)

stock bool:st_planned(id)
{
	if(g_PlanMoney[id])
		return true

	for(new i;i < g_PlanNum;i++)
		if(g_PlanId[i] == id)
			return true

	return false
}

stock bool:st_changed(id)
{
	if(ARP_GetUserBank(id) != g_StBank[id] || ARP_GetUserWallet(id) != g_StWallet[id])
		return true

	for(new w;w < ST_WORDS;w++)
		if(g_StDirty[id][w])
			return true

	return false
}

// A player the change does not name: left for the next one when the text has no room for him
stock st_player_fit(id)
{
	new len = g_StLen
	st_player(id)
	if(!g_StBad)
		return

	g_StBad = false
	g_StLen = len
	g_St[len] = 0
	g_StAll[id] = true
}

stock st_player(id)
{
	new key[72]
	st_quote(key,charsmax(key),g_StKey[id])

	new bank = g_PlanMoney[id] ? g_PlanBank[id] : ARP_GetUserBank(id)
	new wallet = g_PlanMoney[id] ? g_PlanWallet[id] : ARP_GetUserWallet(id)

	new bool:all = g_StAll[id] || g_StLate
	if(all || bank != g_StBank[id] || wallet != g_StWallet[id])
		st_add("UPDATE %s SET bankmoney='%d',wallet='%d' WHERE authid='%s';",g_TUsers,bank,wallet,key)

	for(new item = 1;item < ST_WORDS * 32 && ARP_ValidItemId(item);item++)
	{
		new plan = -1
		for(new i;i < g_PlanNum;i++)
			if(g_PlanId[i] == id && g_PlanItem[i] == item)
				plan = i

		if(plan < 0 && !all && !(g_StDirty[id][item >> 5] & (1 << (item & 31))))
			continue

		new num = plan < 0 ? ARP_GetUserItemNum(id,item) : g_PlanCount[plan],raw[33],name[68]

		// a full write leaves the kinds he has none of: the core deleted those rows when the count became 0
		if(num < 1 && plan < 0 && !(g_StDirty[id][item >> 5] & (1 << (item & 31))))
			continue

		ARP_GetItemKey(item,raw,32)
		st_quote(name,charsmax(name),raw)
		if(num > 0)
			st_add("INSERT OR REPLACE INTO %s VALUES('%s|%s','%d');",g_TItems,key,name,num)
		else
			st_add("DELETE FROM %s WHERE authidname='%s|%s';",g_TItems,key,name)
	}

	if(g_StBad)
		return

	g_StWrote[id] = true
	g_StBank[id] = bank
	g_StWallet[id] = wallet
	g_StAll[id] = false
	for(new w;w < ST_WORDS;w++)
		g_StDirty[id][w] = 0
}

// The core is about to change a count. ARP_Inventory's answer ends this forward, so this plugin stands before it in plugins.ini.
public ARP_InvOnCount(id,itemid,oldnum,newnum)
{
	#pragma unused oldnum,newnum

	if(id >= 1 && id <= MAX_PLAYERS && itemid >= 1 && itemid < ST_WORDS * 32)
		g_StDirty[id][itemid >> 5] |= 1 << (itemid & 31)

	return 0
}

// ARP has loaded a player: what he has is what the database has
stock st_loaded(id)
{
	ARP_GetUserKey(id,g_StKey[id],35)
	g_StKnown[id] = g_StKey[id][0] && !is_user_bot(id)
	g_StAll[id] = false
	st_clean(id)
}

stock st_clean(id)
{
	g_StBank[id] = ARP_GetUserBank(id)
	g_StWallet[id] = ARP_GetUserWallet(id)
	for(new w;w < ST_WORDS;w++)
		g_StDirty[id][w] = 0
}

// The core is about to write a player. It may do that at once, ahead of changes that wait in the worker's queue with older numbers of his: then he is written
// once more behind them.
stock st_saving(id)
{
	if(g_StCentral || !st_here(id))
		return

	if(!g_StOut)
	{
		st_clean(id)
		return
	}

	g_StAll[id] = true
	st_begin()
	st_player(id)
	st_commit()
}

stock st_gone(id)
{
	g_StKnown[id] = false
	g_StKey[id][0] = 0
	g_StAll[id] = false
}

// A player whose change failed is written whole. True: one was handed over.
stock bool:st_retry()
{
	if(g_StCentral)
		return false

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(st_here(id) && g_StAll[id])
		{
			st_begin()
			st_player(id)
			st_commit()
			return true
		}

	return false
}
