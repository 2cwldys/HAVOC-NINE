#if defined _apollorp_h9person_included
	#endinput
#endif
#define _apollorp_h9person_included

// H9: ApolloRP_H9Person.inc -- one name for one person, for what a plugin keeps about him over a reconnect (ARP_H9Stuck's wait, ARP_H9Admin's hold).
//
// Not the engine's authid by itself: everybody who comes through HAVOC 9's relay into a game at home, and everybody on a LAN, has the same one there (ID_LOOPBACK, ID_LAN) and the
// same address, so what was kept for one of them held for all.
//
// The plugin sets a native filter that lets h9p_ natives be missing (a server without h9_presence).

#include <amxmodx>
#include <h9_presence>

#define H9PERSON_LEN 48

// his havoc9.org account, "a<number>"; 0: none is proved (yet)
stock bool:h9_person_account(id,key[],len)
{
	new acct = is_plugin_loaded("h9_presence.amxx",true) >= 0 ? h9p_account(id) : 0
	key[0] = 0
	if(acct > 0)
		formatex(key,len,"a%d",acct)
	return acct > 0
}

// the id his game has for this server (h9_clientid, docs/CUSTOM_XASH_USERID.txt), else the engine's authid when it is his alone, else his address and his number on this server
stock h9_person_game(id,key[],len)
{
	new text[H9PERSON_LEN]
	get_user_info(id,"h9_clientid",text,charsmax(text))
	if(text[0])
	{
		formatex(key,len,"c%s",text)
		return
	}
	get_user_authid(id,key,len)
	if(key[0] && containi(key,"LOOPBACK") == -1 && containi(key,"PENDING") == -1 && containi(key,"LAN") == -1 && containi(key,"UNKNOWN") == -1 && !equali(key,"STEAM_0:0") && !equali(key,"BOT")
		&& !equali(key,"HLTV"))
		return
	get_user_ip(id,text,charsmax(text),1)
	formatex(key,len,"ip %s %d",text,get_user_userid(id))
}

stock h9_person_key(id,key[],len)
{
	if(!h9_person_account(id,key,len))
		h9_person_game(id,key,len)
}
