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

RETURN TO THE HIVE. A gate's "Return to the hive" goes where the server finds an open hive server, else another open city, in the list
havoc9.org gives the server (ARP_H9Gate, hive_answer). A server whose list is empty (a map the site does not list as a port, or no answer)
and that names no home server (arp_h9_gate_home) sends this game H9Go "hive <n>", n the players who go together, when this game says
it reads it (the userinfo key _h9hive 1; an older game is sent nothing new and the server does as it always did). This game then looks
itself: it asks havoc9.org for its list again (h9_servers), asks each server the list authenticates (o and r of _h9srv, at most HIVE_MOST)
for its map and players through the engine's NetAPI, and picks as the server would (h9go::PickReturn): the h9_tsrp_hive server with
the most players that has room for n, else another city (h9_tsrp_, not open space, not a test map) with room, the busiest. It tells the
server with the client command "h9_gate_hive <address> <name>", or "h9_gate_nohive" when it found none; the server then holds the
player in the transporter's light as for any way back and sends H9Go with that address, which this game, and each follower's game,
follows only when havoc9.org's list authenticates it, as for a ship ("Beaming to <name>"). With h9_gate_nohive the server loads the hive
in the player's own game when he runs it, and tells him so; anywhere else it says that no hive server is open. The server names no
address with "hive": an address only ever comes from this game's own authenticated list. cl_h9_gatetravel 0 and the browser game say
so and answer nothing (the server gives up after a while); a second "hive" within AGAIN seconds is not followed.

cl_h9_shiptravel (1; 0 = my game stays on the server when the ship I am aboard leaves for another one)
cl_h9_gatetravel (1; 0 = my game stays on the server when a gate sends me out to an adventure map)
*/

#include "hud.h"
#include "h9_vidinit.h" // H9: a new size of the window is no new map
#include "cl_util.h"
#include "parsemsg.h"
#include "vgui_TeamFortressViewport.h"
#include "h9_travel.h"
#include "h9_travel_calc.h"
#include "net_api.h"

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

// "Return to the hive", looked for by this game (H9Go "hive")
const int HIVE_MOST = 24;           // the most servers of havoc9.org's list asked
const float HIVE_FRESH = 2.0f;      // seconds a list read before has to change (h9_servers asks at most every 20 seconds)
const float HIVE_QUERY = 3.0f;      // seconds each server has to answer
const float HIVE_PICKED = 180.0f;   // seconds the server has to send this game to the server it picked
const int HIVE_CONTEXT = 0x48390000; // NetAPI contexts: this, the round (0 - 255) times 64, the index
enum
{
	HIVE_IDLE,
	HIVE_LIST, // havoc9.org's list is asked for
	HIVE_ASK   // the servers on it are asked for their map and players
};
int s_hive = HIVE_IDLE;
int s_hiveRoom;
int s_hiveRound;
int s_hiveLeft;                     // servers that have not answered yet
int s_hiveNum;
float s_hiveUntil;
float s_hiveLast = -1000.0f;
char s_hiveGen[16];                 // _h9srv_gen as the ask began
h9go::Srv s_hiveSrv[HIVE_MOST];
char s_hivePick[h9go::ADDRESS_SIZE]; // the server this game picked, and until when the H9Go to it is the gate's
float s_hivePickUntil;
bool s_beam;                        // the address followed is the gate's: "Beaming to"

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

	// the gate's "Return to the hive": this game looks for an open hive server in havoc9.org's list
	int room = 0;
	if (h9go::HiveParse(address, &room))
	{
		if (s_hive != HIVE_IDLE || now - s_hiveLast < AGAIN)
			return 1;
		if (!s_cvGate || s_cvGate->value == 0.0f)
		{
			gEngfuncs.Con_Printf("The gate looks for an open hive server. cl_h9_gatetravel is 0: this game stays here.\n");
			return 1;
		}
#ifdef __EMSCRIPTEN__
		gEngfuncs.Con_Printf("The gate looks for an open hive server. The browser game cannot go to another server.\n");
		CenterPrint("The browser game cannot go to another server");
		return 1;
#else
		s_hiveLast = now;
		s_hive = HIVE_LIST;
		s_hiveRoom = room;
		snprintf(s_hiveGen, sizeof(s_hiveGen), "%s", Cvar("_h9srv_gen"));
		// no list read yet: it has the whole wait to come; else a fresh one is given a moment
		s_hiveUntil = now + (atoi(s_hiveGen) > 0 ? HIVE_FRESH : ASK);
		gEngfuncs.pfnClientCmd("h9_servers\n");
		gEngfuncs.Con_Printf("Looking for an open hive server...\n");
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
	// the server this game picked for the gate's "Return to the hive": the gate's cvar, and the gate's words
	const bool beam = !ship && s_hivePick[0] && now < s_hivePickUntil && !strcmp(address, s_hivePick);
	if (beam)
	{
		if (!s_cvGate || s_cvGate->value == 0.0f)
		{
			gEngfuncs.Con_Printf("The gate beams you to %s (%s). cl_h9_gatetravel is 0: this game stays here.\n", s_name, address);
			return 1;
		}
	}
	else if (!s_cvTravel || s_cvTravel->value == 0.0f)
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
	s_beam = beam;
	s_hivePick[0] = 0;
	gEngfuncs.pfnClientCmd("h9_servers\n");
	if (beam)
		gEngfuncs.Con_Printf("Beaming to %s (%s).\n", s_name, s_address);
	else
		gEngfuncs.Con_Printf("The ship leaves for %s (%s).\n", s_name, s_address);
	return 1;
}

// A server of the list answers with its details (map, players, slots), or does not in time
void HiveAnswer(struct net_response_s* r)
{
	if (!r || s_hive != HIVE_ASK)
		return;
	const int at = r->context - HIVE_CONTEXT;
	const int i = at % 64;
	if (at < 0 || at / 64 != (s_hiveRound & 255) || i >= s_hiveNum)
		return;
	h9go::Srv& s = s_hiveSrv[i];
	if (s.up || s.max < 0)
		return; // answered already
	if (r->error != NET_SUCCESS || !r->response)
	{
		s.max = -1; // no answer: it does not count
		s_hiveLeft--;
		return;
	}
	char v[64];
	const char* info = (const char*)r->response;
	h9go::InfoValue(info, "map", s.map, sizeof(s.map));
	h9go::InfoValue(info, "current", v, sizeof(v));
	s.players = atoi(v);
	h9go::InfoValue(info, "max", v, sizeof(v));
	s.max = atoi(v);
	if (s.max < 0)
		s.max = 0;
	h9go::InfoValue(info, "hostname", v, sizeof(v));
	h9go::CleanName(s.name, sizeof(s.name), v);
	if (!s.name[0])
		snprintf(s.name, sizeof(s.name), "%s", s.address);
	s.up = true;
	s_hiveLeft--;
}

// havoc9.org's list is in, or the wait is over: each server it authenticates is asked for its map and players
void HiveAsk(float now)
{
	char list[HIVE_MOST][h9go::ADDRESS_SIZE];
	s_hiveNum = h9go::ListAuthenticated(Cvar("_h9srv"), list, HIVE_MOST);
	s_hiveLeft = s_hiveNum;
	s_hiveRound = (s_hiveRound + 1) & 255;
	s_hive = HIVE_ASK;
	s_hiveUntil = now + HIVE_QUERY + 0.5f;
	if (!s_hiveNum || !gEngfuncs.pNetAPI)
	{
		s_hiveNum = s_hiveLeft = 0;
		return;
	}
	gEngfuncs.pNetAPI->InitNetworking();
	for (int i = 0; i < s_hiveNum; i++)
	{
		h9go::Srv& s = s_hiveSrv[i];
		memset(&s, 0, sizeof(s));
		snprintf(s.address, sizeof(s.address), "%s", list[i]);
		netadr_t adr;
		memset(&adr, 0, sizeof(adr));
		if (!gEngfuncs.pNetAPI->StringToAdr(list[i], &adr))
		{
			s.max = -1;
			s_hiveLeft--;
			continue;
		}
		gEngfuncs.pNetAPI->SendRequest(HIVE_CONTEXT + s_hiveRound * 64 + i, NETAPI_REQUEST_DETAILS, 0, HIVE_QUERY, &adr, HiveAnswer);
	}
}

// Every server has answered, or the wait is over: the pick, told to the server
void HivePick(float now)
{
	int which = -1;
	const int kind = h9go::PickReturn(s_hiveSrv, s_hiveNum, s_hiveRoom, &which);
	s_hive = HIVE_IDLE;
	if (kind == h9go::PICK_NONE || which < 0)
	{
		gEngfuncs.Con_Printf("No hive server is open (%d server(s) of havoc9.org's list asked).\n", s_hiveNum);
		gEngfuncs.pfnClientCmd("h9_gate_nohive\n");
		return;
	}
	const h9go::Srv& s = s_hiveSrv[which];
	snprintf(s_hivePick, sizeof(s_hivePick), "%s", s.address);
	s_hivePickUntil = now + HIVE_PICKED;
	gEngfuncs.Con_Printf("%s: %s (%s, %s, %d/%d)\n", kind == h9go::PICK_HIVE ? "An open hive server" : "No hive server is open; an open city",
		s.name, s.address, s.map, s.players, s.max);
	char cmd[128];
	snprintf(cmd, sizeof(cmd), "h9_gate_hive \"%s\" \"%s\"\n", s.address, s.name); // in quotes: a tokenizer may split at the colon
	gEngfuncs.pfnClientCmd(cmd);
}

void HiveFrame()
{
	if (s_hive == HIVE_IDLE)
		return;
	const float now = gEngfuncs.GetAbsoluteTime();
	if (s_hive == HIVE_LIST)
	{
		if (now >= s_hiveUntil || strcmp(Cvar("_h9srv_gen"), s_hiveGen))
			HiveAsk(now);
		return;
	}
	if (s_hiveLeft <= 0 || now >= s_hiveUntil)
		HivePick(now);
}
}

void H9Travel_Init()
{
	s_cvTravel = CVAR_CREATE("cl_h9_shiptravel", "1", FCVAR_ARCHIVE);
	s_cvGate = CVAR_CREATE("cl_h9_gatetravel", "1", FCVAR_ARCHIVE);
	CVAR_CREATE("_h9hive", "1", 0); // the server sends H9Go "hive" only to a game that says it reads it (ARP_H9Gate)
	gEngfuncs.pfnHookUserMsg("H9Go", __MsgFunc_H9Go);
}

void H9Travel_VidInit()
{
	if (H9VidInit_Resize())
		return;
	s_address[0] = 0;
	s_hive = HIVE_IDLE;
	s_hivePick[0] = 0;
}

void H9Travel_Frame()
{
	HiveFrame();
	if (!s_address[0])
		return;

	const bool known = h9go::Authenticated(Cvar("_h9srv"), s_address);
	if (!known && gEngfuncs.GetAbsoluteTime() < s_until)
		return; // the list may still come

	if (known)
	{
		char cmd[96];
		snprintf(cmd, sizeof(cmd), "connect %s\n", s_address);
		gEngfuncs.Con_Printf("%s %s.\n", s_beam ? "Beaming to" : "Docking with", s_name);
		char say[96];
		snprintf(say, sizeof(say), "%s %s", s_beam ? "Beaming to" : "Docking with", s_name);
		gEngfuncs.Cvar_Set("_h9join_next", say); // the head of the engine's join screen (cl_h9join.c)
		gEngfuncs.pfnClientCmd(cmd);
	}
	else
	{
		gEngfuncs.Con_Printf("%s (%s) is not a server that HAVOC 9 authenticates: this game does not %s there.\n", s_name, s_address,
			s_beam ? "beam" : "follow the ship");
		char text[160];
		snprintf(text, sizeof(text), "%s %s\nHAVOC 9 does not know that server, so you stay here", s_beam ? "The gate would beam you to" : "The ship went to", s_name);
		CenterPrint(text);
	}
	s_address[0] = 0;
}
