#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <nvault>
#include <ApolloRP>
#include <ApolloRP_VGui>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Cover>

// H9: ARP_H9Greet -- nobody knows a stranger's name (arp_h9_greet 1).
//
// A character is a "Stranger" to everybody he has not met: in the window of who is looked at (ARP_Core: no name, no job and no level; the affiliation stays, the clothes show it), in
// the talk around him, in the menu of the use key, in an exchange, a search and a show, and in the player's own game (the voice labels, a chat bubble's heading, the inventory's list of who
// is near). The menu of the use key (ARP_H9Ctx) has "Greet" on a stranger: he is asked, and when he greets back both know each other from then on. A bot always greets back.
//
// MEMBERS OF ONE FACTION know each other without a greeting: the Republic, the Insurrection, or the same player-made faction (sides(), as ARP_H9Turrets judges a side). The
// Proletarians are no faction.
//
// WHO KNOWS WHOM is kept with the character, not with the player: a new character knows nobody and nobody knows it. A central character's list is a field of its data at havoc9.org
// ("known", ARP_H9Central: H9Greet_Load, H9Greet_Get, H9Greet_Drop), so it goes along to every server; a local one's is in the vault arp_h9_known. The latest MOST are kept.
//
// What keeps the real name: out of character chat, phones and the police radio, the scoreboard, the logs, and what goes to an admin.
//
// OTHER PLUGINS ask with h9_stranger and h9_name_for (include\ApolloRP_H9Cover.inc: the forward ARP_H9_KnowsAsk, answered here). ARP_H9Ctx calls H9Greet_Why and H9Greet_Do.
// A player's game gets the user message H9Known when it changes: 16 bytes, bit (n - 1) set while player n is a stranger to him (client.dll, h9_known.cpp).

#define TOKEN 12
#define MOST 150
#define LIST_LEN 1500            // MOST of them, a comma after each
#define ASK 15                   // seconds a greeting waits for its answer
#define MASK_CELLS 4             // 128 players
#define GREET_KEYS (MENU_KEY_1|MENU_KEY_2)
#define TICK_TASK 6240
#define LOAD_TASK 6300           // + player

new const g_Menu[] = "ARP_H9Greet"

new p_On
new g_MsgKnown
new bool:g_Adventure
new g_Vault = INVALID_HANDLE

new g_Token[MAX_PLAYERS + 1][TOKEN]          // his character as the lists name it; empty for a bot and until it is loaded
new g_Local[MAX_PLAYERS + 1][40]             // the vault's key of a local character; empty for a central one
new Array:g_List[MAX_PLAYERS + 1]            // whom his character knows, the oldest first
new bool:g_Met[MAX_PLAYERS + 1][MAX_PLAYERS + 1]
new g_Side[MAX_PLAYERS + 1]
new g_Sent[MAX_PLAYERS + 1][MASK_CELLS]
new bool:g_Told[MAX_PLAYERS + 1]
new g_By[MAX_PLAYERS + 1]                    // who has greeted him and waits for an answer
new Float:g_Till[MAX_PLAYERS + 1]
new g_Text[LIST_LEN]

public plugin_precache()
	g_MsgKnown = engfunc(EngFunc_RegUserMsg,"H9Known",16)

public plugin_init()
{
	register_plugin("ARP - H9 Greet","1.0","HAVOC 9")

	// 1: a character is a stranger to everybody he has not greeted, but for his own faction. 0: everybody's name is known, as in stock ARP
	p_On = register_cvar("arp_h9_greet","0")

	register_menucmd(register_menuid(g_Menu),GREET_KEYS,"Answer")
	register_message(get_user_msgid("SayText"),"MsgSay")
	set_task(1.0,"Tick",TICK_TASK,_,_,"b")

	new map[8]
	get_mapname(map,charsmax(map))
	g_Adventure = equali(map,"adv_",4) != 0
}

public ARP_Init()
{
	ARP_RegisterPlugin("H9 Greet","1.0","HAVOC 9","Strangers have no name until they are greeted")
	ARP_RegisterEvent("Player_Ready","EventReady")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason
	remove_task(TICK_TASK)
	pause("d")
}

public plugin_end()
{
	if(g_Vault != INVALID_HANDLE)
		nvault_close(g_Vault)
}

public client_putinserver(id)
	forget(id)

public client_disconnected(id)
	forget(id)

// nobody knows him and he knows nobody
forget(id)
{
	remove_task(LOAD_TASK + id)
	g_Local[id][0] = 0
	g_Side[id] = 0
	g_Told[id] = false
	character(id,"")
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_By[p] == id)
			g_By[p] = 0
}

// ---------------------------------------------------------------------------------------------------------------------- the characters

// He plays this character now ("" none). Its list is empty until list_read
character(id,const token[])
{
	copy(g_Token[id],TOKEN - 1,token)
	if(g_List[id])
		ArrayClear(g_List[id])
	g_By[id] = 0
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		g_Met[id][p] = false
		g_Met[p][id] = p != id && listed(p,g_Token[id])
	}
}

bool:listed(id,const token[])
	return token[0] && g_List[id] && ArrayFindString(g_List[id],token) >= 0

list_read(id,const text[])
{
	if(!g_List[id])
		g_List[id] = ArrayCreate(TOKEN,16)
	ArrayClear(g_List[id])

	new token[TOKEN],at,n
	for(;;)
	{
		new c = text[at++]
		if(c && c != ',')
		{
			if(n < TOKEN - 1)
				token[n++] = c
			continue
		}
		token[n] = 0
		if(n)
			ArrayPushString(g_List[id],token)
		n = 0
		if(!c)
			break
	}
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(p != id && listed(id,g_Token[p]))
			g_Met[id][p] = true
}

list_write(id,text[],len)
{
	new token[TOKEN],at,n = g_List[id] ? ArraySize(g_List[id]) : 0
	text[0] = 0
	for(new i;i < n;i++)
	{
		ArrayGetString(g_List[id],i,token,TOKEN - 1)
		at += formatex(text[at],len - at,"%s%s",at ? "," : "",token)
	}
	return at
}

// From now on he knows the other. One without a character of his own (a bot) is known as long as both are here
learn(id,other)
{
	g_Met[id][other] = true
	if(!g_Token[id][0] || !g_Token[other][0] || listed(id,g_Token[other]))
		return

	if(!g_List[id])
		g_List[id] = ArrayCreate(TOKEN,16)
	while(ArraySize(g_List[id]) >= MOST)
		ArrayDeleteItem(g_List[id],0)
	ArrayPushString(g_List[id],g_Token[other])

	if(g_Local[id][0])
	{
		list_write(id,g_Text,charsmax(g_Text))
		if(vault())
			nvault_set(g_Vault,g_Local[id],g_Text)
	}
	else if(callfunc_begin("H9Central_Save","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_end()
	}
}

bool:vault()
{
	if(g_Vault == INVALID_HANDLE)
		g_Vault = nvault_open("arp_h9_known")
	return g_Vault != INVALID_HANDLE
}

// A central character is c<number>: the number. A local one goes by its key in ARP's tables, which can be long: x and a number made of it
token_of(const key[],out[],len)
{
	if(key[0] == 'c' && is_str_num(key[1]))
	{
		copy(out,len,key[1])
		return
	}
	new h = 5381
	for(new i;key[i];i++)
		h = h * 33 + key[i]
	formatex(out,len,"x%x",h)
}

// ARP_Core has loaded a character: a local one, unless ARP_H9Central brings its own a moment later (H9Greet_Load)
public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len
	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || is_user_bot(id))
		return
	remove_task(LOAD_TASK + id)
	set_task(0.5,"LoadLocal",LOAD_TASK + id)
}

public LoadLocal(task)
{
	new id = task - LOAD_TASK
	if(!is_user_connected(id) || central(id))
		return

	new key[36],token[TOKEN]
	if(callfunc_begin("H9_CharKeyOf","ARP_Core.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_array(key,sizeof key,true)
	callfunc_push_int(charsmax(key))
	callfunc_end()
	if(!key[0])
		return

	token_of(key,token,TOKEN - 1)
	character(id,token)
	formatex(g_Local[id],charsmax(g_Local[]),"%s",key)
	g_Text[0] = 0
	if(vault())
	{
		nvault_get(g_Vault,g_Local[id],g_Text,charsmax(g_Text))
		nvault_touch(g_Vault,g_Local[id])
	}
	list_read(id,g_Text)
}

bool:central(id)
{
	if(callfunc_begin("H9Central_InPlay","ARP_H9Central.amxx") != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() > 0
}

// ARP_H9Central (callfunc): his central character (c<number>) is in play, and this is its list
public H9Greet_Load(id,const member[],const text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return
	new token[TOKEN]
	remove_task(LOAD_TASK + id)
	g_Local[id][0] = 0
	token_of(member,token,TOKEN - 1)
	character(id,token)
	list_read(id,text)
}

// ... its list for a save: 1 and the text, 0 when it is empty, -1 when none is loaded
public H9Greet_Get(id,text[],len)
{
	text[0] = 0
	if(id < 1 || id > MAX_PLAYERS || !g_Token[id][0] || g_Local[id][0])
		return -1
	return list_write(id,text,len) ? 1 : 0
}

// ... it is no longer in play: the local one's is read
public H9Greet_Drop(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return
	character(id,"")
	remove_task(LOAD_TASK + id)
	set_task(0.5,"LoadLocal",LOAD_TASK + id)
}

// ---------------------------------------------------------------------------------------------------------------------- who knows whom

// The side he stands on, as ARP_H9Turrets judges it
side_of(id)
{
	if(callfunc_begin("H9Turret_Side","ARP_H9Turrets.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_int(0)
		return callfunc_end()
	}
	return ARP_H9_SideOf(id)
}

bool:mates(a,b)
	return g_Side[a] == g_Side[b] && (g_Side[a] == ARP_H9_TEAM_MSR || g_Side[a] == ARP_H9_TEAM_INSURRECTION || g_Side[a] > ARP_H9_SIDE_BASE)

bool:knows(id,other)
	return id == other || g_Met[id][other] || mates(id,other)

// include\ApolloRP_H9Cover.inc, h9_stranger: 1 he knows the other, 2 the other is a stranger to him, 0 names are open to all
public ARP_H9_KnowsAsk(viewer,id)
{
	if(!get_pcvar_num(p_On) || viewer < 1 || viewer > MAX_PLAYERS || id < 1 || id > MAX_PLAYERS)
		return 0
	return knows(viewer,id) ? 1 : 2
}

// Once a second: the sides, and to each player's game who is a stranger to him, when that has changed
public Tick()
{
	new players[MAX_PLAYERS],num,on = get_pcvar_num(p_On)
	get_players(players,num)
	for(new i;i < num;i++)
		g_Side[players[i]] = on ? side_of(players[i]) : 0

	for(new i;i < num;i++)
	{
		new id = players[i]
		if(is_user_bot(id) || h9vgui_protocol(id) < 1)
			continue
		new mask[MASK_CELLS],bool:same = g_Told[id]
		if(on)
			for(new k;k < num;k++)
				if(!knows(id,players[k]))
					mask[(players[k] - 1) / 32] |= 1 << ((players[k] - 1) % 32)
		for(new c;c < MASK_CELLS;c++)
			if(mask[c] != g_Sent[id][c])
				same = false
		if(same)
			continue

		g_Told[id] = true
		engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgKnown,Float:{0.0,0.0,0.0},id)
		for(new c;c < MASK_CELLS;c++)
		{
			g_Sent[id][c] = mask[c]
			for(new b;b < 4;b++)
				write_byte((mask[c] >>> (b * 8)) & 255)
		}
		message_end()
	}
}

// On an adventure map plain talk is the game's own (ARP_TalkArea leaves it alone): "name: words" goes to each player by itself
public MsgSay(msgid,dest,id)
{
	if(!g_Adventure || !get_pcvar_num(p_On) || id < 1 || id > MAX_PLAYERS || get_msg_args() < 2)
		return PLUGIN_CONTINUE
	new from = get_msg_arg_int(1)
	if(from < 1 || from > MAX_PLAYERS || !is_user_connected(from) || knows(id,from))
		return PLUGIN_CONTINUE

	new text[192],name[33]
	get_msg_arg_string(2,text,charsmax(text))
	get_user_name(from,name,charsmax(name))
	if(replace(text,charsmax(text),name,H9_STRANGER))
		set_msg_arg_string(2,text)
	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- the greeting

// ARP_H9Ctx (callfunc): the entry on this player. 0: none (they know each other), 1: he can be greeted, 2: he has been and has not answered yet
public H9Greet_Why(id,target)
{
	new cover[33]
	if(!get_pcvar_num(p_On) || id < 1 || id > MAX_PLAYERS || target < 1 || target > MAX_PLAYERS || (knows(id,target) && knows(target,id)))
		return 0
	// who is disguised passes for somebody else: his own name is not for a greeting
	if(h9_cover(id,cover,32) || h9_cover(target,cover,32))
		return 0
	return g_By[target] == id && get_gametime() < g_Till[target] ? 2 : 1
}

// ... he greets him
public H9Greet_Do(id,target)
{
	if(H9Greet_Why(id,target) != 1 || !is_user_alive(id) || !is_user_alive(target))
		return 0

	// a bot greets back, and so has somebody who greeted him first
	if(is_user_bot(target) || (g_By[id] == target && get_gametime() < g_Till[id]))
	{
		meet(id,target)
		return 1
	}
	if(g_By[target] && get_gametime() < g_Till[target])
	{
		client_print(id,print_chat,"[ARP] Somebody else is greeting them. Wait a moment.")
		return 0
	}

	g_By[target] = id
	g_Till[target] = get_gametime() + float(ASK)
	arpvgui_show_menu(target,GREET_KEYS,"Greeting^n^nA stranger greets you.^nIf you greet back, you will^nknow each other's names.^n^n1. Greet back^n2. Ignore",ASK,g_Menu,"arpgreet.ask","Greeting")
	client_print(id,print_chat,"[ARP] You greet the stranger.")
	return 1
}

public Answer(id,key)
{
	new by = g_By[id]
	g_By[id] = 0
	if(!by || !is_user_connected(by))
		return PLUGIN_HANDLED

	if(get_gametime() >= g_Till[id])
		client_print(id,print_chat,"[ARP] The moment has passed.")
	else if(key)
		client_print(by,print_chat,"[ARP] The stranger does not greet you back.")
	else
		meet(by,id)
	return PLUGIN_HANDLED
}

meet(a,b)
{
	g_By[a] = g_By[a] == b ? 0 : g_By[a]
	g_By[b] = g_By[b] == a ? 0 : g_By[b]
	learn(a,b)
	learn(b,a)
	introduce(a,b)
	introduce(b,a)
}

introduce(id,other)
{
	new name[33]
	h9_seen_name(other,name,charsmax(name))
	client_print(id,print_chat,"[ARP] You now know %s.",name)
}
