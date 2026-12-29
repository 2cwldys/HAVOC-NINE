#if defined _arp_h9web_included
	#endinput
#endif
#define _arp_h9web_included

// ApolloRP_H9Web.inc -- a player of the browser game (havoc9.org/webclient).
//
// The page puts h9_web 1 into the player's userinfo (havoc9.org\webclient\client.js). A player can change their own userinfo, so this only decides
// what is OFFERED and what is said. It protects nothing: what a browser game cannot do fails in that game by itself (reTS cl_dll\h9_travel.cpp
// answers no H9Go there, and its engine has no h9_ship_join or h9_adv_start), and each plugin goes on checking every right as for anybody.
//
// What a browser game cannot do: start a game of its own, and follow a ship or a gate out of this server. Ships are not for it at all (ARP_H9Ships):
// a player of it buys, sells, fits, flies and boards none, and a ship they own from the desktop game waits for them as it is.

#define H9_WEB_ONLY "Desktop client only: havoc9.org/downloads"
#define H9_WEB_SHIPS "Ships need the downloaded game: havoc9.org/downloads"

stock bool:h9_is_web(id)
{
	// a loop to MAX_PLAYERS reaches numbers that are no slot of this server, and get_user_info would end the caller there
	if(id < 1 || id > get_maxplayers())
		return false

	new web[4]
	get_user_info(id,"h9_web",web,charsmax(web))
	return web[0] == '1'
}
