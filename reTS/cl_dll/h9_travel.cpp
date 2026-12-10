/*
h9_travel.cpp -- H9: a ship flies to another server, and the people aboard go there too

The server the ship leaves sends the user message H9Go (ARP_H9Ships): the other server's address and its name. This game then
connects to it by itself. What a server says is not enough for that: the address must be one that havoc9.org authenticates,
read from the site's own list (the engine's _h9srv, cl_h9auth.c), which is asked for again first. Any other address is
named in the console and nothing else happens, so a server cannot send its players wherever it likes.

A ship that goes to open space has no address: H9Go names "h9_tsrp_space" and the ship's number instead, also when a guest
presses Join on an invite. The engine's h9_ship_join then asks havoc9.org, as this game's own account, whether and how it gets
aboard (cl_h9ships.c), so a server can name any ship and opens none with it.

On the other side H9Go says "aboard": the player comes into play by himself, and the welcome window and the weapon menu that a
join puts up are shut.

A gate on a city map (ARP_H9Gate) sends "adv <map>": an adventure map that this game starts as its own, with the character kept
(h9_adv_start, cl_h9ships.c). A server names a map of the player's own game and never an address.

When the gate takes a leader into his own game, those tagged to him get "follow" and his name: the engine's h9_follow_join asks
havoc9.org, as this game's own account, whether the leader's game lets this player in, and comes in through the relay when it does.
The server names no game and no address.

cl_h9_shiptravel (1; 0 = my game stays on the server when the ship I am aboard leaves for another one)
cl_h9_gatetravel (1; 0 = my game stays on the server when a gate sends me out to an adventure map)
*/

#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_travel.h"
#include "h9_travel_calc.h"

namespace
{
const float ASK = 6.0f;   // seconds havoc9.org's list has to come in; after that the one that is there counts
const float AGAIN = 20.0f; // a second message this soon is not followed

cvar_t* s_cvTravel;
cvar_t* s_cvGate;
char s_address[64];
char s_name[64];
float s_until;
float s_last = -1000.0f;

const char* Cvar(const char* name)
{
	const char* s = gEngfuncs.pfnGetCvarString(name);
	return s ? s : "";
}

int __MsgFunc_H9Go(const char* pszName, int iSize, void* pbuf)
{
	BEGIN_READ(pbuf, iSize);
	char address[64];
	h9go::CleanName(address, sizeof(address), READ_STRING());
	h9go::CleanName(s_name, sizeof(s_name), READ_STRING());

	if (!strcmp(address, "aboard"))
	{
		if (gViewPort)
			gViewPort->HideWelcome();
		if (gHUD.m_TSBuyMenu.IsUp())
			gHUD.m_TSBuyMenu.Close();
		return 1;
	}

	const float now = gEngfuncs.GetAbsoluteTime();

	// the gate of a city: an adventure map of this player's own game, never an address
	char adv[48];
	int advSlot = 0;
	if (h9go::AdvParse(address, adv, sizeof(adv), &advSlot))
	{
		if (now - s_last < AGAIN)
			return 1;
		if (!s_cvGate || s_cvGate->value == 0.0f)
		{
			gEngfuncs.Con_Printf("The gate opens on %s. cl_h9_gatetravel is 0: this game stays here.\n", adv);
			return 1;
		}
#ifdef __EMSCRIPTEN__
		gEngfuncs.Con_Printf("The gate opens on %s. The browser game cannot follow it.\n", adv);
		return 1;
#else
		s_last = now;
		char cmd[96];
		snprintf(cmd, sizeof(cmd), "h9_adv_start %s %d\n", adv, advSlot);
		gEngfuncs.Con_Printf("Through the gate, to %s.\n", adv);
		gEngfuncs.pfnClientCmd(cmd);
		return 1;
#endif
	}

	// the leader went through the gate into his own game: follow him, if havoc9.org lets this player in
	if (h9go::IsFollow(address))
	{
		if (now - s_last < AGAIN)
			return 1;
		if (!s_cvGate || s_cvGate->value == 0.0f)
		{
			gEngfuncs.Con_Printf("%s went through the gate into their own game. cl_h9_gatetravel is 0: this game stays here.\n", s_name);
			return 1;
		}
#ifdef __EMSCRIPTEN__
		gEngfuncs.Con_Printf("%s went through the gate into their own game. The browser game cannot follow.\n", s_name);
		return 1;
#else
		s_last = now;
		gEngfuncs.Con_Printf("Following %s through the gate.\n", s_name);
		gEngfuncs.pfnClientCmd("h9_follow_join\n");
		return 1;
#endif
	}

	const int ship = h9go::ShipOf(address);
	if ((!ship && !h9go::AddressOk(address)) || now - s_last < AGAIN)
		return 1;
	if (!s_cvTravel || s_cvTravel->value == 0.0f)
	{
		gEngfuncs.Con_Printf("The ship leaves for %s (%s). cl_h9_shiptravel is 0: this game stays here.\n", s_name, address);
		return 1;
	}

#ifdef __EMSCRIPTEN__
	// the browser's game reaches the server of its own page and no other
	gEngfuncs.Con_Printf("The ship leaves for %s (%s). The browser game cannot follow it.\n", s_name, address);
	return 1;
#endif
	s_last = now;
	if (ship)
	{
		char cmd[48];
		snprintf(cmd, sizeof(cmd), "h9_ship_join %d\n", ship);
		gEngfuncs.Con_Printf("The way to %s, aboard ship %d.\n", s_name, ship);
		gEngfuncs.pfnClientCmd(cmd);
		return 1;
	}
	strcpy(s_address, address);
	s_until = now + ASK;
	gEngfuncs.pfnClientCmd("h9_servers\n");
	gEngfuncs.Con_Printf("The ship leaves for %s (%s).\n", s_name, s_address);
	return 1;
}
}

void H9Travel_Init()
{
	s_cvTravel = CVAR_CREATE("cl_h9_shiptravel", "1", FCVAR_ARCHIVE);
	s_cvGate = CVAR_CREATE("cl_h9_gatetravel", "1", FCVAR_ARCHIVE);
	gEngfuncs.pfnHookUserMsg("H9Go", __MsgFunc_H9Go);
}

void H9Travel_VidInit()
{
	s_address[0] = 0;
}

void H9Travel_Frame()
{
	if (!s_address[0])
		return;

	const bool known = h9go::Authenticated(Cvar("_h9srv"), s_address);
	if (!known && gEngfuncs.GetAbsoluteTime() < s_until)
		return; // the list may still come

	if (known)
	{
		char cmd[96];
		snprintf(cmd, sizeof(cmd), "connect %s\n", s_address);
		gEngfuncs.Con_Printf("Docking with %s.\n", s_name);
		char say[96];
		snprintf(say, sizeof(say), "Docking with %s", s_name);
		gEngfuncs.Cvar_Set("_h9join_next", say); // the head of the engine's join screen (cl_h9join.c)
		gEngfuncs.pfnClientCmd(cmd);
	}
	else
	{
		gEngfuncs.Con_Printf("%s (%s) is not a server that HAVOC 9 authenticates: this game does not follow the ship there.\n", s_name, s_address);
		char text[160];
		snprintf(text, sizeof(text), "The ship went to %s\nHAVOC 9 does not know that server, so you stay here", s_name);
		CenterPrint(text);
	}
	s_address[0] = 0;
}
