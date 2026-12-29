#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <nvault>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_VGui>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Cover>

// H9: ARP_H9Radio -- the Radio, an item (docs\ARP_RADIO.txt), on roleplay and adventure maps.
//
// Whoever carries one and has it on hears everybody who speaks on the same channel, wherever he is on the map. A channel is a number from 100.0 to 999.9. Two are
// encrypted: the Republic's (arp_h9_radio_msr) and the Insurrection's (arp_h9_radio_ins). Only who stands on that side (H9Turret_Side of ARP_H9Turrets, as the
// faction turrets judge it) can tune them, hear them and speak on them, and that is looked at with every line, so it ends with the membership.
//
// USING the item, or /r alone, opens its menu: on and off, the channel, the encrypted channel, speak. /freq 145.5 tunes it, /r <words> and the console command
// arp_radio <words> (for a key: bind x "messagemode arp_radio") speak. Not while dead, handcuffed, in jail or with a taped mouth.
//
// WHAT A LISTENER GETS: the user message H9Radio (client.dll, h9_radiomsg.cpp: a plate at the left of the screen) when his game says it draws it (the userinfo key
// _h9arpvgui is 2 or more), else a line of chat; and the words in the speaker's voice, muffled as by a set (H9Tts_Radio of h9_tts). A stranger is "Unknown voice" (ARP_H9Greet).
//
//   H9Radio: byte flags (1 encrypted, 2 his own words), string the channel, string who speaks, string the words
//
// KEPT with the character: the channel and whether it is on. A central character's in its data at havoc9.org ("radio", ARP_H9Central: H9Radio_Load, H9Radio_Get,
// H9Radio_Drop), a local one's in the vault arp_h9_radio.

#define RADIO_NAME "Radio"
#define FREQ_MIN 1000            // in tenths
#define FREQ_MAX 9999
#define WORDS 128                // of a line
#define GAP 1.0                  // seconds between two lines of one player
#define MENU_KEYS (MENU_KEY_1|MENU_KEY_2|MENU_KEY_3|MENU_KEY_4|MENU_KEY_0)
#define LOAD_TASK 6500           // + player

new const g_Menu[] = "ARP_H9Radio"

new p_On,p_Msr,p_Ins
new g_MsgRadio
new g_Item
new g_Vault = INVALID_HANDLE

new g_Freq[MAX_PLAYERS + 1]      // the channel in tenths
new g_Open[MAX_PLAYERS + 1]      // the last one that is open to all: the encrypted channel's entry goes back to it
new bool:g_Live[MAX_PLAYERS + 1] // switched on
new g_Local[MAX_PLAYERS + 1][40] // the vault's key of a local character; empty for a central one
new Float:g_Last[MAX_PLAYERS + 1]

public plugin_precache()
	g_MsgRadio = engfunc(EngFunc_RegUserMsg,"H9Radio",-1)

public plugin_init()
{
	register_plugin("ARP - H9 Radio","1.0","HAVOC 9")

	// 1: the Radio is an item, and works. 0: no such item (read when the items are registered: a change needs a map change)
	p_On = register_cvar("arp_h9_radio","0")
	// the encrypted channels, 100.0 to 999.9; "": that side has none
	p_Msr = register_cvar("arp_h9_radio_msr","417.5")
	p_Ins = register_cvar("arp_h9_radio_ins","233.1")

	register_clcmd("arp_radio","CmdRadio",-1,"<words> - speaks on the radio; for a key: bind x ^"messagemode arp_radio^"")
	register_clcmd("arp_radio_freq","CmdFreq",-1,"<100.0 to 999.9> - tunes the radio")
	register_menucmd(register_menuid(g_Menu),MENU_KEYS,"Pick")
	ARP_AddChat(_,"Said")
	arpvgui_init("arpradio")

	for(new id;id <= MAX_PLAYERS;id++)
		blank(id)
}

public ARP_Init()
{
	ARP_RegisterPlugin("H9 Radio","1.0","HAVOC 9","The Radio: channels, and an encrypted one for each faction")
	ARP_RegisterEvent("Player_Ready","EventReady")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason
	pause("d")
}

public ARP_RegisterItems()
{
	if(h9_cfg_num("arp_h9_radio",0))
		g_Item = ARP_RegisterItem(RADIO_NAME,"_Radio","A handheld radio. Use to tune it, /r to speak.",0)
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

forget(id)
{
	remove_task(LOAD_TASK + id)
	g_Local[id][0] = 0
	g_Last[id] = 0.0
	blank(id)
}

// a radio nobody has touched
blank(id)
{
	g_Freq[id] = g_Open[id] = FREQ_MIN
	g_Live[id] = true
}

// ---------------------------------------------------------------------------------------------------------------------- the channels

// "145.5" or "145" in tenths; 0 for what is no channel
tenths(const text[])
{
	new n,i,digits
	for(;text[i] >= '0' && text[i] <= '9' && digits < 4;i++,digits++)
		n = n * 10 + text[i] - '0'
	n *= 10
	if(text[i] == '.' || text[i] == ',')
	{
		i++
		if(text[i] < '0' || text[i] > '9')
			return 0
		n += text[i++] - '0'
	}
	return digits && !text[i] && n >= FREQ_MIN && n <= FREQ_MAX ? n : 0
}

side_channel(side)
{
	new text[12]
	if(side == ARP_H9_TEAM_MSR)
		get_pcvar_string(p_Msr,text,charsmax(text))
	else if(side == ARP_H9_TEAM_INSURRECTION)
		get_pcvar_string(p_Ins,text,charsmax(text))
	return tenths(text)
}

// whose encrypted channel this is, 0 when it is open to all
owner_of(freq)
{
	if(freq == side_channel(ARP_H9_TEAM_MSR))
		return ARP_H9_TEAM_MSR
	return freq == side_channel(ARP_H9_TEAM_INSURRECTION) ? ARP_H9_TEAM_INSURRECTION : 0
}

// the side he stands on, as ARP_H9Turrets judges it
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

bool:may(id,freq)
{
	new owner = owner_of(freq)
	return !owner || side_of(id) == owner
}

bool:has(id)
	return g_Item && get_pcvar_num(p_On) && ARP_GetUserItemNum(id,g_Item) > 0

bool:tune(id,freq)
{
	if(!freq)
	{
		client_print(id,print_chat,"[ARP] A channel is a number from 100.0 to 999.9, as in /freq 145.5")
		return false
	}
	if(!may(id,freq))
	{
		client_print(id,print_chat,"[ARP] %d.%d is encrypted: you hear only noise.",freq / 10,freq % 10)
		return false
	}
	g_Freq[id] = freq
	if(!owner_of(freq))
		g_Open[id] = freq
	keep(id)
	return true
}

// ---------------------------------------------------------------------------------------------------------------------- the menu

public _Radio(id,ItemId)
{
	#pragma unused ItemId
	show(id)
}

show(id)
{
	new text[320],n,freq = g_Freq[id],owner = owner_of(freq),mine = side_of(id),own = side_channel(mine),keys = MENU_KEY_1|MENU_KEY_2|MENU_KEY_4|MENU_KEY_0
	n = formatex(text,charsmax(text),"Radio^n^nChannel %d.%d%s^n^n",freq / 10,freq % 10,!owner ? "" : owner == mine ? ", encrypted" : ", encrypted: no access")
	n += formatex(text[n],charsmax(text) - n,"1. Switch it %s^n2. Tune a channel^n",g_Live[id] ? "off" : "on")
	if(own)
	{
		keys |= MENU_KEY_3
		if(freq == own)
			n += formatex(text[n],charsmax(text) - n,"3. Leave the encrypted channel (%d.%d)^n",g_Open[id] / 10,g_Open[id] % 10)
		else
			n += formatex(text[n],charsmax(text) - n,"3. Encrypted channel of the %s^n",mine == ARP_H9_TEAM_MSR ? "Republic" : "Insurrection")
	}
	n += formatex(text[n],charsmax(text) - n,"4. Speak (/r)^n^n0. Close")
	arpvgui_show_menu(id,keys,text,-1,g_Menu,"arpradio.menu","Radio")
}

public Pick(id,key)
{
	if(!has(id))
		return PLUGIN_HANDLED
	switch(key)
	{
		case 0:
		{
			g_Live[id] = !g_Live[id]
			client_print(id,print_chat,"[ARP] The radio is %s.",g_Live[id] ? "on" : "off")
			keep(id)
			show(id)
		}
		case 1:
		{
			client_print(id,print_chat,"[ARP] Type a channel from 100.0 to 999.9 and press Enter.")
			client_cmd(id,"messagemode arp_radio_freq")
		}
		case 2:
		{
			new own = side_channel(side_of(id))
			if(own && tune(id,g_Freq[id] == own ? g_Open[id] : own))
				show(id)
		}
		case 3: client_cmd(id,"messagemode arp_radio")
	}
	return PLUGIN_HANDLED
}

public CmdFreq(id)
{
	new text[16]
	read_args(text,charsmax(text))
	remove_quotes(text)
	trim(text)
	if(id && text[0])
		freq_said(id,text)
	return PLUGIN_HANDLED
}

freq_said(id,const text[])
{
	if(!has(id))
		client_print(id,print_chat,"[ARP] You have no radio.")
	else if(tune(id,tenths(text)))
		client_print(id,print_chat,"[ARP] The radio is on channel %d.%d%s.",g_Freq[id] / 10,g_Freq[id] % 10,g_Live[id] ? "" : ", and switched off")
}

// ---------------------------------------------------------------------------------------------------------------------- speaking

// arp_radio <words>: said as /r <words>, so that whatever holds his chat back holds this back too
public CmdRadio(id)
{
	new text[WORDS]
	read_args(text,charsmax(text))
	remove_quotes(text)
	trim(text)
	if(!id || !text[0])
		return PLUGIN_HANDLED
	replace_all(text,charsmax(text),"^"","'")
	client_cmd(id,"say ^"/r %s^"",text)
	return PLUGIN_HANDLED
}

public Said(id,Mode,Args[])
{
	#pragma unused Mode
	if(Args[0] != '/' || !get_pcvar_num(p_On) || !g_Item)
		return PLUGIN_CONTINUE

	new text[WORDS]
	if(equali(Args,"/freq ",6))
	{
		copy(text,15,Args[6])
		trim(text)
		freq_said(id,text)
		return PLUGIN_HANDLED
	}
	if(!equali(Args,"/r",2) || (Args[2] && Args[2] != ' '))
		return PLUGIN_CONTINUE

	copy(text,charsmax(text),Args[2])
	trim(text)
	if(!has(id))
		client_print(id,print_chat,"[ARP] You have no radio.")
	else if(!text[0])
		show(id)
	else
		speak(id,text)
	return PLUGIN_HANDLED
}

bool:asked(const func[],const plugin[],id)
{
	if(callfunc_begin(func,plugin) != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() > 0
}

speak(id,text[])
{
	new freq = g_Freq[id],Float:now = get_gametime()
	if(!is_user_alive(id))
		return
	if(!g_Live[id])
		client_print(id,print_chat,"[ARP] Your radio is switched off.")
	else if(asked("H9_Restrained","ARP_JailMod.amxx",id))
		client_print(id,print_chat,"[ARP] You can't use the radio while you are restrained.")
	else if(asked("H9Talk_Gagged","ARP_TalkArea.amxx",id))
		client_print(id,print_chat,"[ARP] Your mouth is taped, you can't talk!")
	else if(!may(id,freq))
		client_print(id,print_chat,"[ARP] %d.%d is encrypted, and you have no access to it any more.",freq / 10,freq % 10)
	else if(now < g_Last[id] + GAP && now >= g_Last[id])
		return
	else
		send(id,freq,text)
}

send(id,freq,const text[])
{
	g_Last[id] = get_gametime()

	new players[MAX_PLAYERS],num,to[MAX_PLAYERS],n,channel[8],name[33],key[4]
	new owner = owner_of(freq)
	formatex(channel,charsmax(channel),"%d.%d",freq / 10,freq % 10)
	get_players(players,num,"ach")
	for(new i;i < num;i++)
	{
		new p = players[i]
		if(p != id && (!g_Live[p] || g_Freq[p] != freq || !has(p) || (owner && side_of(p) != owner)))
			continue

		if(h9_stranger(p,id))
			copy(name,charsmax(name),"Unknown voice")
		else
			h9_name_for(p,id,name,charsmax(name))

		get_user_info(p,"_h9arpvgui",key,charsmax(key))
		if(str_to_num(key) >= 2)
		{
			engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgRadio,Float:{0.0,0.0,0.0},p)
			write_byte((owner ? 1 : 0) | (p == id ? 2 : 0))
			write_string(channel)
			write_string(name)
			write_string(text)
			message_end()
		}
		else
			client_print(p,print_chat,"[RADIO %s] %s: %s",channel,name,text)
		if(p != id)
			to[n++] = p
	}
	if(n && callfunc_begin("H9Tts_Radio","h9_tts.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_str(text,false)
		callfunc_push_array(to,n,false)
		callfunc_push_int(n)
		callfunc_end()
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the characters

// "<channel> <on> <the last open channel>", in tenths
state_write(id,text[],len)
	return formatex(text,len,"%d %d %d",g_Freq[id],g_Live[id] ? 1 : 0,g_Open[id])

state_read(id,const text[])
{
	new freq[8],live[4],open[8]
	blank(id)
	if(parse(text,freq,charsmax(freq),live,charsmax(live),open,charsmax(open)) < 3)
		return
	g_Freq[id] = clamp(str_to_num(freq),FREQ_MIN,FREQ_MAX)
	g_Open[id] = clamp(str_to_num(open),FREQ_MIN,FREQ_MAX)
	g_Live[id] = live[0] != '0'
}

bool:vault()
{
	if(g_Vault == INVALID_HANDLE)
		g_Vault = nvault_open("arp_h9_radio")
	return g_Vault != INVALID_HANDLE
}

keep(id)
{
	if(g_Local[id][0])
	{
		new text[24]
		state_write(id,text,charsmax(text))
		if(vault())
			nvault_set(g_Vault,g_Local[id],text)
	}
	else if(callfunc_begin("H9Central_Save","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_end()
	}
}

// ARP_Core has loaded a character: a local one, unless ARP_H9Central brings its own a moment later (H9Radio_Load)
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
	if(!is_user_connected(id) || asked("H9Central_InPlay","ARP_H9Central.amxx",id))
		return

	new key[36],text[24]
	if(callfunc_begin("H9_CharKeyOf","ARP_Core.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_array(key,sizeof key,true)
	callfunc_push_int(charsmax(key))
	callfunc_end()
	if(!key[0])
		return

	copy(g_Local[id],charsmax(g_Local[]),key)
	if(vault())
	{
		nvault_get(g_Vault,g_Local[id],text,charsmax(text))
		nvault_touch(g_Vault,g_Local[id])
	}
	state_read(id,text)
}

// ARP_H9Central (callfunc): his central character is in play, and its data's "radio" is this ("" for none)
public H9Radio_Load(id,const text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return
	remove_task(LOAD_TASK + id)
	g_Local[id][0] = 0
	state_read(id,text)
}

// ... what to save: 1 and the text, 0 when it is as a new one is, -1 when this server does not know
public H9Radio_Get(id,text[],len)
{
	text[0] = 0
	if(id < 1 || id > MAX_PLAYERS || !get_pcvar_num(p_On) || g_Local[id][0])
		return -1
	if(g_Live[id] && g_Freq[id] == FREQ_MIN && g_Open[id] == FREQ_MIN)
		return 0
	state_write(id,text,len)
	return 1
}

// ... it is no longer in play: the local one's is read
public H9Radio_Drop(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return
	blank(id)
	remove_task(LOAD_TASK + id)
	set_task(0.5,"LoadLocal",LOAD_TASK + id)
}
