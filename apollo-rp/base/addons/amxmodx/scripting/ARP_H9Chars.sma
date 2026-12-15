#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>

// A record of Apollo RP for each character. The adventure plugin (msscript) lets a player keep several characters on a server; without HAVOC 9's central database
// Apollo RP has one record for a player: wallet, bank, job, items, properties, ship, faction. With arp_h9_chars 1 each of the characters has its own.
//
// A record is found by its key (ARP_Core's ArpKey). The first character a player loads here takes the record the player has already, under the player's own key;
// each further one gets a key of its own, and with it a new record. Which character has which key is in the table arp_h9_chars. A row stays when its character is
// deleted: a later character never finds the record of an earlier one.
//
// msscript gives every character an id that never changes (8 hex digits) and says which one is in play, again and again until the answer is 1:
//   arp_h9_char <player> <character>       answer in the cvar arp_h9_char_got: 1 its record is loaded, 0 not yet
//   arp_h9_char_out <player>               the player leaves the world: the record is saved and let go, until the next arp_h9_char
//   arp_h9_char_del <player> <character>   whether it may be deleted: 1, or 0 and the reason in arp_h9_char_why (it owns a ship, or leads a faction)
// With the switch off, for a bot, for a player ARP saves nothing for, and while the characters are central (ARP_H9Central keeps those), the answer is always 1.
// H9Chars_Settled (callfunc) tells ARP_H9Carry whether the record in play is the msscript character's, before it keeps that character's Strength.

#define KEY_LEN 36
#define CHAR_LEN 12

enum
{
	ROWS_NONE = 0,   // not asked for
	ROWS_ASKED,
	ROWS_HERE
}

new p_On
new p_Got
new p_Why

new Trie:g_KeyOf                                   // "<player>:<character>" -> its key
new g_Rows[MAX_PLAYERS + 1]
new g_Num[MAX_PLAYERS + 1]                         // characters of his the table knows
new g_Own[MAX_PLAYERS + 1][KEY_LEN]                // the key ARP found for him at the join
new g_Char[MAX_PLAYERS + 1][CHAR_LEN]              // the one whose record is asked for or loaded
new bool:g_Loading[MAX_PLAYERS + 1]
new bool:g_Out[MAX_PLAYERS + 1]
new bool:g_Made

public plugin_init()
{
	register_plugin("ARP - H9 Characters","1.0","HAVOC 9")

	p_On = register_cvar("arp_h9_chars","0")
	p_Got = register_cvar("arp_h9_char_got","0")
	p_Why = register_cvar("arp_h9_char_why","")

	register_srvcmd("arp_h9_char","CmdChar")
	register_srvcmd("arp_h9_char_out","CmdOut")
	register_srvcmd("arp_h9_char_del","CmdDel")

	g_KeyOf = TrieCreate()

	ARP_RegisterEvent("Player_Ready","EventReady")
}

public client_putinserver(id)
	chars_forget(id)

public client_disconnected(id)
	chars_forget(id)

chars_forget(id)
{
	g_Rows[id] = ROWS_NONE
	g_Num[id] = 0
	g_Own[id][0] = 0
	g_Char[id][0] = 0
	g_Loading[id] = false
	g_Out[id] = false
}

bool:chars_central()
	return callfunc_begin("H9Central_Keeps","ARP_H9Central.amxx") == 1 && callfunc_end() != 0

// the player has characters of his own here
bool:chars_for(id)
{
	if(!get_pcvar_num(p_On) || chars_central() || is_user_bot(id) || ARP_SqlHandle() == Empty_Handle)
		return false

	new authid[KEY_LEN]
	get_user_authid(id,authid,KEY_LEN - 1)

	return containi(authid,"PENDING") == -1 && containi(authid,"LAN") == -1 && !equali(authid,"STEAM_0:0") && containi(authid,"UNKNOWN") == -1
}

// ARP_H9Carry (callfunc): 1 when the record ARP has him under is that of the character msscript has in play, 0 while it is not yet (let go, another one asked
// for, or none since he came), so that what msscript says of one character is never kept with another's record. 1 where the characters are not this plugin's
public H9Chars_Settled(id)
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || !chars_for(id))
		return 1

	return g_Char[id][0] && !g_Out[id] && !g_Loading[id] && ARP_PlayerReady(id) ? 1 : 0
}

chars_answer(num)
{
	set_pcvar_num(p_Got,num)

	return PLUGIN_HANDLED
}

chars_player(who[],len)
{
	new text[8]
	read_argv(1,text,7)
	read_argv(2,who,len)
	new id = str_to_num(text)

	return id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) ? id : 0
}

// 8 hex digits: part of a key, and of a query
bool:chars_valid(const who[])
{
	new i
	while((who[i] >= '0' && who[i] <= '9') || (who[i] >= 'a' && who[i] <= 'f'))
		i++

	return i == 8 && !who[i]
}

public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return PLUGIN_CONTINUE

	g_Loading[id] = false
	g_Out[id] = false

	// the first record of his stay is the one under his own key
	if(!g_Own[id][0] && chars_for(id))
	{
		ARP_GetUserKey(id,g_Own[id],KEY_LEN - 1)
		chars_ask(id)
	}

	return PLUGIN_CONTINUE
}

chars_ask(id)
{
	if(!g_Made)
	{
		g_Made = true
		ARP_CleverQuery(ARP_SqlHandle(),"DoneHandle","CREATE TABLE IF NOT EXISTS arp_h9_chars (owner VARCHAR(36) NOT NULL,charid VARCHAR(12) NOT NULL,charkey VARCHAR(36) NOT NULL,PRIMARY KEY (owner,charid))")
	}

	new own[72],query[160],data[2]
	copy(own,71,g_Own[id])
	ARP_SqlEscape(own,71)
	formatex(query,159,"SELECT charid,charkey FROM arp_h9_chars WHERE owner='%s'",own)
	data[0] = id
	data[1] = get_user_userid(id)
	g_Rows[id] = ROWS_ASKED
	ARP_CleverQuery(ARP_SqlHandle(),"RowsHandle",query,data,2)
}

public RowsHandle(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(!is_user_connected(id) || get_user_userid(id) != data[1])
		return PLUGIN_CONTINUE

	// asked again by the next arp_h9_char: without the table nobody is given a record that may be another character's
	if(failstate != TQUERY_SUCCESS || errnum)
	{
		log_amx("[ARP] characters: the list of a player's characters could not be read (%s).",error)
		g_Rows[id] = ROWS_NONE

		return PLUGIN_CONTINUE
	}

	new who[CHAR_LEN],key[KEY_LEN],name[24]
	for(g_Num[id] = 0;SQL_MoreResults(query);g_Num[id]++)
	{
		SQL_ReadResult(query,0,who,CHAR_LEN - 1)
		SQL_ReadResult(query,1,key,KEY_LEN - 1)
		formatex(name,23,"%d:%s",id,who)
		TrieSetString(g_KeyOf,name,key)
		SQL_NextRow(query)
	}
	g_Rows[id] = ROWS_HERE

	return PLUGIN_CONTINUE
}

public DoneHandle(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		log_amx("[ARP] characters: a character could not be written (%s).",error)

	return PLUGIN_CONTINUE
}

// the key of one of his characters; make: it gets one when it has none
bool:chars_key(id,const who[],key[],bool:make)
{
	new name[24]
	formatex(name,23,"%d:%s",id,who)

	// the trie keeps what another player of this slot had: an id is never given twice, so nothing of it is found
	if(TrieGetString(g_KeyOf,name,key,KEY_LEN - 1))
		return true

	if(!make)
		return false

	if(!g_Num[id])
		copy(key,KEY_LEN - 1,g_Own[id])
	else
	{
		new a = 5381,b = 52711
		for(new i;g_Own[id][i];i++)
		{
			a = a * 33 + g_Own[id][i]
			b = b * 31 ^ g_Own[id][i]
		}
		formatex(key,KEY_LEN - 1,"CH_%08x%08x_%s",a,b,who)
	}

	new own[72],quoted[72],query[256]
	copy(own,71,g_Own[id])
	copy(quoted,71,key)
	ARP_SqlEscape(own,71)
	ARP_SqlEscape(quoted,71)
	formatex(query,255,"INSERT INTO arp_h9_chars (owner,charid,charkey) VALUES ('%s','%s','%s')",own,who,quoted)
	ARP_CleverQuery(ARP_SqlHandle(),"DoneHandle",query)

	TrieSetString(g_KeyOf,name,key)
	g_Num[id]++

	return true
}

public CmdChar()
{
	new who[CHAR_LEN],id = chars_player(who,CHAR_LEN - 1)

	if(!id)
		return chars_answer(0)
	if(!chars_for(id) || !chars_valid(who))
		return chars_answer(1)

	if(g_Loading[id] || g_Rows[id] == ROWS_ASKED)
		return chars_answer(0)

	if(equal(g_Char[id],who) && !g_Out[id])
		return chars_answer(ARP_PlayerReady(id) ? 1 : 0)

	// ARP has not found him yet
	if(!g_Own[id][0])
	{
		if(ARP_PlayerReady(id))
		{
			ARP_GetUserKey(id,g_Own[id],KEY_LEN - 1)
			chars_ask(id)
		}

		return chars_answer(0)
	}

	if(g_Rows[id] != ROWS_HERE)
	{
		chars_ask(id)

		return chars_answer(0)
	}

	new key[KEY_LEN],have[KEY_LEN]
	chars_key(id,who,key,true)
	ARP_GetUserKey(id,have,KEY_LEN - 1)

	if(!g_Out[id] && ARP_PlayerReady(id) && equal(key,have))
	{
		copy(g_Char[id],CHAR_LEN - 1,who)

		return chars_answer(1)
	}

	chars_detach(id)
	if(callfunc_begin("H9_CharKey","ARP_Core.amxx") == 1)
	{
		// his own key is found again as at the join
		g_Loading[id] = true
		callfunc_push_int(id)
		callfunc_push_str(equal(key,g_Own[id]) ? "" : key,false)
		if(callfunc_end() == 1)
			copy(g_Char[id],CHAR_LEN - 1,who)
		else
			g_Loading[id] = false
	}

	return chars_answer(0)
}

// the windows over his inventory are closed and the arrangement written
chars_detach(id)
{
	if(callfunc_begin("InvDetach","ARP_Inventory.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_end()
	}
}

public CmdOut()
{
	new who[CHAR_LEN],id = chars_player(who,CHAR_LEN - 1)

	if(!id || !chars_for(id) || g_Out[id] || g_Loading[id] || !ARP_PlayerReady(id))
		return chars_answer(0)

	chars_detach(id)
	if(callfunc_begin("H9_CharOut","ARP_Core.amxx") == 1)
	{
		callfunc_push_int(id)
		if(callfunc_end() == 1)
		{
			g_Out[id] = true
			g_Char[id][0] = 0

			return chars_answer(1)
		}
	}

	return chars_answer(0)
}

chars_count(const func[],const plugin[],const key[])
{
	if(callfunc_begin(func,plugin) != 1)
		return 0

	callfunc_push_str(key,false)

	return callfunc_end()
}

public CmdDel()
{
	new who[CHAR_LEN],id = chars_player(who,CHAR_LEN - 1),key[KEY_LEN]
	set_pcvar_string(p_Why,"")

	if(!id)
		return chars_answer(0)
	if(!chars_for(id) || !chars_valid(who))
		return chars_answer(1)

	if(g_Rows[id] != ROWS_HERE)
	{
		set_pcvar_string(p_Why,"Your characters are still being read. Try again in a moment")

		return chars_answer(0)
	}

	if(!chars_key(id,who,key,false))
		return chars_answer(1)

	if(chars_count("H9Ships_OfKey","ARP_H9Ships.amxx",key) > 0)
		set_pcvar_string(p_Why,"It owns a ship. Transfer or scuttle the ship first")
	else if(chars_count("H9Factions_Leads","ARP_H9Factions.amxx",key) > 0)
		set_pcvar_string(p_Why,"It leads a faction. Make somebody else the leader first")
	else
		return chars_answer(1)

	return chars_answer(0)
}
